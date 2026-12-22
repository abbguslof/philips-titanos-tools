/* namkeys: the TV remote through appmgr's NAM protocol. See namkeys.h.
 *
 * Interfaces, read from the live firmware (extracted_010026):
 *  - libnam.so: int LIBNAM_APP_Register(const char *name, ST_LIBNAM_APP_CB cb)
 *    takes the 12-byte callback struct by value (r1-r3) and serves NPC
 *    "<name>.<pid>". NAMAppServer::onTransact code 1 carries
 *    {timeout, command, size, payload} and runs cb.sendCommand(command,
 *    payload, timeout) on a worker thread; libnam rounds the payload buffer
 *    up to 256 bytes. LIBNAM_APP_ChangeState(state) sends
 *    EN_LIBNAM_ACMD_CHANGE_STATE {pid, state}.
 *  - nvtdet DWARF: ST_LIBNAM_APP_CB {sendCommand, getParameter, setParameter},
 *    EN_LIBNAM_MCMD_* values, ST_LIBNAM_MCMD_SET_STATE {state, argvlen, argv[]}.
 *  - nbrowser NBAppManager::implSendCommand: EN_LIBNAM_MCMD_SEND_KEY copies 0x54
 *    bytes into a DFBWindowEvent (DirectFB 1.7.7: 84 bytes on 32-bit ARM).
 */
#define _GNU_SOURCE
#include "namkeys.h"
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

typedef struct {
    int32_t (*sendCommand)(uint32_t command, void *payload, int32_t timeout);
    int32_t (*getParameter)(uint32_t parameter, void *payload);
    int32_t (*setParameter)(uint32_t parameter, void *payload);
} nam_app_cb;

/* DFBWindowEvent field offsets (DirectFB 1.7.7, 32-bit). */
enum {
    DFB_TYPE = 4,
    DFB_KEY_CODE = 44,
    DFB_KEY_ID = 48,
    DFB_KEY_SYMBOL = 52,
    DFB_MODIFIERS = 56,
    DFB_TV_SEC = 72,
    DFB_TV_USEC = 76,
};
#define DWET_KEYDOWN 0x100u
#define DWET_KEYUP 0x200u

#define LAST_REPLY_US 200000

static uint32_t rd32(const uint8_t *p, size_t offset)
{
    uint32_t v;
    memcpy(&v, p + offset, sizeof v);
    return v;
}

bool namkeys_decode(uint32_t command, const void *payload, struct namkeys_event *out)
{
    if (!payload || !out)
        return false;
    const uint8_t *p = payload;
    memset(out, 0, sizeof *out);
    out->command = command;
    switch (command) {
    case NAMKEYS_CMD_SEND_KEY: {
        uint32_t type = rd32(p, DFB_TYPE);
        if (type != DWET_KEYDOWN && type != DWET_KEYUP)
            return false;
        out->type = NAMKEYS_KEY;
        out->pressed = type == DWET_KEYDOWN;
        out->key_code = (int32_t)rd32(p, DFB_KEY_CODE);
        out->key_id = rd32(p, DFB_KEY_ID);
        out->key_symbol = rd32(p, DFB_KEY_SYMBOL);
        out->modifiers = rd32(p, DFB_MODIFIERS);
        out->time_ms = rd32(p, DFB_TV_SEC) * 1000u + rd32(p, DFB_TV_USEC) / 1000u;
        return true;
    }
    case NAMKEYS_CMD_SET_STATE:
        out->type = NAMKEYS_STATE;
        out->state = rd32(p, 0);
        return true;
    case NAMKEYS_CMD_CONTROL_APP_SUSPEND:
        out->type = NAMKEYS_SUSPEND;
        return true;
    case NAMKEYS_CMD_CONTROL_APP_RESUME:
        out->type = NAMKEYS_RESUME;
        return true;
    default:
        /* Unknown layout; libnam's buffer is at least 256 bytes. */
        out->type = NAMKEYS_OTHER;
        memcpy(out->raw, p, sizeof out->raw);
        return true;
    }
}

static struct {
    void *nam;
    int (*app_register)(const char *, nam_app_cb);
    int (*app_unregister)(void);
    int (*app_change_state)(int);
    pthread_mutex_t lock; /* orders callbacks against namkeys_stop */
    bool accepting;
    bool told_to_leave; /* appmgr's last SET_STATE was BACKGROUND or KILL */
    int pipe_read, pipe_write;
} g = { .lock = PTHREAD_MUTEX_INITIALIZER, .pipe_read = -1, .pipe_write = -1 };

/* libnam's worker thread. */
static int32_t on_send_command(uint32_t command, void *payload, int32_t timeout)
{
    (void)timeout;
    struct namkeys_event ev;
    if (!namkeys_decode(command, payload, &ev))
        return 0;
    pthread_mutex_lock(&g.lock);
    if (ev.type == NAMKEYS_STATE)
        g.told_to_leave = ev.state == NAMKEYS_STATE_BACKGROUND || ev.state == NAMKEYS_STATE_KILL;
    if (g.accepting) {
        ssize_t n;
        do
            n = write(g.pipe_write, &ev, sizeof ev); /* < PIPE_BUF: atomic */
        while (n < 0 && errno == EINTR);
        if (n < 0)
            fprintf(stderr, "[namkeys] dropped command %#x: %s\n", command, strerror(errno));
    }
    pthread_mutex_unlock(&g.lock);
    return 0;
}

static int32_t on_get_parameter(uint32_t parameter, void *payload)
{
    (void)parameter;
    (void)payload;
    return 0;
}

static int32_t on_set_parameter(uint32_t parameter, void *payload)
{
    (void)parameter;
    (void)payload;
    return 0;
}

static void close_pipe(void)
{
    if (g.pipe_read >= 0)
        close(g.pipe_read);
    if (g.pipe_write >= 0)
        close(g.pipe_write);
    g.pipe_read = g.pipe_write = -1;
}

int namkeys_start(const char *app_name, const char *libnam_path, const char *libnpc_path)
{
    if (!app_name || g.pipe_read >= 0)
        return -1;
    if (libnpc_path && !dlopen(libnpc_path, RTLD_NOW | RTLD_GLOBAL)) {
        fprintf(stderr, "[namkeys] %s\n", dlerror());
        return -1;
    }
    if (!g.nam) {
        g.nam = dlopen(libnam_path ? libnam_path : "libnam.so", RTLD_NOW | RTLD_LOCAL);
        if (!g.nam) {
            fprintf(stderr, "[namkeys] %s\n", dlerror());
            return -1;
        }
        /* Never dlclose: libnam keeps worker threads running. */
        g.app_register = (int (*)(const char *, nam_app_cb))dlsym(g.nam, "LIBNAM_APP_Register");
        g.app_unregister = (int (*)(void))dlsym(g.nam, "LIBNAM_APP_Unregister");
        g.app_change_state = (int (*)(int))dlsym(g.nam, "LIBNAM_APP_ChangeState");
    }
    if (!g.app_register || !g.app_unregister || !g.app_change_state) {
        fprintf(stderr, "[namkeys] libnam lacks LIBNAM_APP_Register/Unregister/ChangeState\n");
        return -1;
    }
    int fds[2];
    if (pipe2(fds, O_CLOEXEC | O_NONBLOCK) != 0) {
        fprintf(stderr, "[namkeys] pipe: %s\n", strerror(errno));
        return -1;
    }
    g.pipe_read = fds[0];
    g.pipe_write = fds[1];
    pthread_mutex_lock(&g.lock);
    g.accepting = true;
    g.told_to_leave = false;
    pthread_mutex_unlock(&g.lock);

    nam_app_cb cb = { on_send_command, on_get_parameter, on_set_parameter };
    int ret = g.app_register(app_name, cb);
    if (ret != 0) {
        fprintf(stderr, "[namkeys] LIBNAM_APP_Register(%s) = %d\n", app_name, ret);
        pthread_mutex_lock(&g.lock);
        g.accepting = false;
        pthread_mutex_unlock(&g.lock);
        close_pipe();
        return -1;
    }
    return 0;
}

int namkeys_fd(void)
{
    return g.pipe_read;
}

bool namkeys_read(struct namkeys_event *out)
{
    if (g.pipe_read < 0)
        return false;
    ssize_t n;
    do
        n = read(g.pipe_read, out, sizeof *out);
    while (n < 0 && errno == EINTR);
    return n == (ssize_t)sizeof *out;
}

int namkeys_request_state(uint32_t state)
{
    if (!g.app_change_state || g.pipe_read < 0)
        return -1;
    return g.app_change_state((int)state);
}

void namkeys_stop(void)
{
    if (g.pipe_read < 0)
        return;
    pthread_mutex_lock(&g.lock);
    g.accepting = false;
    pthread_mutex_unlock(&g.lock);
    g.app_unregister();
    close_pipe();
}

void namkeys_leave(void)
{
    if (g.pipe_read < 0)
        return;
    pthread_mutex_lock(&g.lock);
    bool told = g.told_to_leave;
    pthread_mutex_unlock(&g.lock);
    if (!told && namkeys_request_state(NAMKEYS_STATE_BACKGROUND) == 0) {
        for (int i = 0; i < 100 && !told; i++) {
            usleep(10000);
            pthread_mutex_lock(&g.lock);
            told = g.told_to_leave;
            pthread_mutex_unlock(&g.lock);
        }
        if (!told)
            fprintf(stderr, "[namkeys] appmgr did not answer the BACKGROUND request\n");
    }
    /* We learn of a command before libnam has sent the reply to it. */
    usleep(LAST_REPLY_US);
    namkeys_stop();
}

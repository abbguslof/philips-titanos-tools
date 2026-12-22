/* A stand-in for the TV's libnam.so (board/lib/nlib) for host tests.
 *
 * Same entry points and calling convention as the real library:
 *   int LIBNAM_APP_Register(const char *name, ST_LIBNAM_APP_CB cb)   (struct by value)
 *   int LIBNAM_APP_Unregister(void)
 *   int LIBNAM_APP_ChangeState(int state)
 * and the callbacks are called as libnam's worker thread calls them:
 *   sendCommand(command, payload, timeout)
 */
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct {
    int32_t (*sendCommand)(uint32_t command, void *payload, int32_t timeout);
    int32_t (*getParameter)(uint32_t parameter, void *payload);
    int32_t (*setParameter)(uint32_t parameter, void *payload);
} ST_LIBNAM_APP_CB;

static ST_LIBNAM_APP_CB g_cb;
static char g_name[64];
static uint32_t g_last_state;
static uint32_t g_unregistered;
static uint32_t g_state_requests;
static int g_answer_ms = -1;              /* ChangeState is answered with SET_STATE after this long */
static volatile int g_transaction;        /* appmgr is sending us something */
static uint32_t g_unregistered_too_early; /* the real appmgr hangs for good then */

int LIBNAM_APP_Register(const char *name, ST_LIBNAM_APP_CB cb)
{
    if (!name)
        return -1;
    strncpy(g_name, name, sizeof g_name - 1);
    g_cb = cb;
    return 0;
}

int LIBNAM_APP_Unregister(void)
{
    g_unregistered++;
    if (g_transaction)
        g_unregistered_too_early++;
    memset(&g_cb, 0, sizeof g_cb);
    return 0;
}

/* As on the TV: appmgr passes the new state back from another thread, and the
 * reply leaves only some time after our callback has returned. */
static void *answer_thread(void *data)
{
    (void)data;
    uint8_t payload[256] = { 0 };
    usleep((useconds_t)g_answer_ms * 1000);
    memcpy(payload, &g_last_state, 4);
    if (g_cb.sendCommand)
        g_cb.sendCommand(0x10000000u, payload, 3000);
    usleep(30000);
    g_transaction = 0;
    return NULL;
}

int LIBNAM_APP_ChangeState(int state)
{
    g_last_state = (uint32_t)state;
    g_state_requests++;
    if (g_answer_ms >= 0) {
        pthread_t t;
        g_transaction = 1;
        pthread_create(&t, NULL, answer_thread, NULL);
        pthread_detach(t);
    }
    return 0;
}

struct delivery {
    uint32_t command;
    uint8_t *payload;
};

static void *deliver_thread(void *data)
{
    struct delivery *d = data;
    if (g_cb.sendCommand)
        g_cb.sendCommand(d->command, d->payload, -1);
    return NULL;
}

/* Test hooks. */
void fake_nam_deliver(uint32_t command, const void *payload, uint32_t size, int own_thread)
{
    /* libnam copies the payload into a buffer rounded up to 256 bytes. */
    struct delivery d = { command, calloc(1, (size + 0xff) & ~0xffu) };
    memcpy(d.payload, payload, size);
    if (own_thread) {
        pthread_t t;
        pthread_create(&t, NULL, deliver_thread, &d);
        pthread_join(t, NULL);
    } else {
        deliver_thread(&d);
    }
    free(d.payload);
}

const char *fake_nam_registered_name(void)
{
    return g_name[0] ? g_name : NULL;
}

uint32_t fake_nam_last_state(void)
{
    return g_last_state;
}

void fake_nam_answer_after(int ms)
{
    g_answer_ms = ms;
}

uint32_t fake_nam_state_requests(void)
{
    return g_state_requests;
}

uint32_t fake_nam_unregistered_too_early(void)
{
    return g_unregistered_too_early;
}

uint32_t fake_nam_unregistered(void)
{
    return g_unregistered;
}

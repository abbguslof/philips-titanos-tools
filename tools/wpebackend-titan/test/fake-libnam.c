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

typedef struct {
    int32_t (*sendCommand)(uint32_t command, void *payload, int32_t timeout);
    int32_t (*getParameter)(uint32_t parameter, void *payload);
    int32_t (*setParameter)(uint32_t parameter, void *payload);
} ST_LIBNAM_APP_CB;

static ST_LIBNAM_APP_CB g_cb;
static char g_name[64];
static uint32_t g_last_state;
static uint32_t g_unregistered;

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
    memset(&g_cb, 0, sizeof g_cb);
    return 0;
}

int LIBNAM_APP_ChangeState(int state)
{
    g_last_state = (uint32_t)state;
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

uint32_t fake_nam_unregistered(void)
{
    return g_unregistered;
}

#define _GNU_SOURCE
#include <dlfcn.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#ifndef NAM_LIB_PATH
#define NAM_LIB_PATH "/mtd_apexe/board/lib/nlib/libnam.so"
#endif

struct app_callbacks {
    int (*get_parameter)(unsigned int, void *);
    int (*set_parameter)(unsigned int, void *);
    int (*send_command)(unsigned int, void *, int);
};

struct process_control {
    char app[40];
    char argument[8192];
    uint32_t operation;
    uint32_t reserved[3];
};

_Static_assert(offsetof(struct process_control, operation) == 0x2028, "NAM operation offset");
_Static_assert(sizeof(struct process_control) == 0x2038, "NAM control request size");

typedef const char *(*version_fn)(void);
typedef int (*probe_fn)(const char *, void *);
typedef int (*send_fn)(unsigned int, void *);
typedef int (*register_fn)(const char *, struct app_callbacks);
typedef void (*unregister_fn)(void);

static int ignore_parameter(unsigned int id, void *value)
{
    (void)id;
    (void)value;
    return -1;
}

static int ignore_command(unsigned int id, void *value, int length)
{
    (void)length;
    return ignore_parameter(id, value);
}

static void sleep_ms(long ms)
{
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

static int read_url(char *out, size_t cap)
{
    if (fgets(out, (int)cap, stdin) == NULL) {
        return -1;
    }
    size_t n = strlen(out);
    while (n > 0 && (out[n - 1] == '\n' || out[n - 1] == '\r')) {
        out[--n] = '\0';
    }
    if (n == 0 || n >= cap - 1) {
        return -1;
    }
    if (strncmp(out, "http://", 7) != 0 && strncmp(out, "https://", 8) != 0) {
        return -1;
    }
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)out[i];
        if (c < 0x20 || c == 0x7f) {
            return -1;
        }
    }
    return 0;
}

static int probe_state(probe_fn probe, uint32_t *pid, uint32_t *state)
{
    uint32_t response[4] = {0, 0, 0, 0};
    int rc = probe("generic", response);
    if (pid != NULL) {
        *pid = response[0];
    }
    if (state != NULL) {
        *state = response[1];
    }
    return rc;
}

static int send_control(send_fn send, uint32_t operation, const char *argument)
{
    struct process_control request;
    memset(&request, 0, sizeof(request));
    memcpy(request.app, "generic", 8);
    request.operation = operation;
    if (argument != NULL) {
        size_t n = strlen(argument);
        if (n >= sizeof(request.argument)) {
            return -2;
        }
        memcpy(request.argument, argument, n + 1);
    }
    return send(0x106, &request);
}

int main(int argc, char **argv)
{
    int probe_only = 0;
    if (argc == 1 || (argc == 2 && strcmp(argv[1], "launch") == 0)) {
        probe_only = 0;
    } else if (argc == 2 && strcmp(argv[1], "probe") == 0) {
        probe_only = 1;
    } else {
        fputs("usage: nam_shortcut launch < URL | probe\n", stderr);
        return 2;
    }

    char url[8192];
    url[0] = '\0';
    if (!probe_only && read_url(url, sizeof(url)) != 0) {
        fputs("invalid URL on stdin\n", stderr);
        return 2;
    }

    void *library = dlopen(NAM_LIB_PATH, RTLD_NOW | RTLD_LOCAL);
    if (library == NULL) {
        fprintf(stderr, "dlopen %s: %s\n", NAM_LIB_PATH, dlerror());
        return 1;
    }
    version_fn version = (version_fn)dlsym(library, "LIBNAM_GetVersion");
    probe_fn probe = (probe_fn)dlsym(library, "LIBNAM_APP_ProbeProcess");
    send_fn send = (send_fn)dlsym(library, "LIBNAM_APP_SendCommand");
    register_fn register_client = (register_fn)dlsym(library, "LIBNAM_APP_Register");
    unregister_fn unregister_client = (unregister_fn)dlsym(library, "LIBNAM_APP_Unregister");
    if (version != NULL) {
        printf("NAM version: %s\n", version());
    }
    if (probe == NULL || send == NULL || register_client == NULL || unregister_client == NULL) {
        fputs("expected NAM exports are unavailable\n", stderr);
        dlclose(library);
        return 1;
    }

    struct app_callbacks callbacks = {ignore_parameter, ignore_parameter, ignore_command};
    char name[64];
    snprintf(name, sizeof(name), "FREETITAN.NAM.%ld", (long)getpid());
    int status = register_client(name, callbacks);
    if (status != 0) {
        fprintf(stderr, "NAM registration failed: %d\n", status);
        dlclose(library);
        return 1;
    }

    int result = 0;
    uint32_t pid = 0;
    uint32_t state = 0;
    if (probe_state(probe, &pid, &state) != 0 || (pid == 0 && state == 0)) {
        fputs("generic shortcut probe failed\n", stderr);
        result = 1;
        goto done;
    }
    if (probe_only) {
        printf("generic pid=%u state=%u\n", pid, state);
        goto done;
    }
    if (state == 3) {
        if (send_control(send, 1, NULL) != 0) {
            fputs("generic shortcut close failed\n", stderr);
            result = 1;
            goto done;
        }
        for (int i = 0; i < 30; i++) {
            sleep_ms(100);
            if (probe_state(probe, &pid, &state) != 0) {
                fputs("generic shortcut probe failed\n", stderr);
                result = 1;
                goto done;
            }
            if (state == 1 || state == 2) {
                break;
            }
        }
    }
    if (state != 1 && state != 2) {
        fprintf(stderr, "generic shortcut is not ready (state %u)\n", state);
        result = 1;
        goto done;
    }
    if (send_control(send, 2, url) != 0) {
        fputs("generic shortcut launch failed\n", stderr);
        result = 1;
        goto done;
    }
    for (int i = 0; i < 60; i++) {
        sleep_ms(100);
        if (probe_state(probe, &pid, &state) != 0) {
            fputs("generic shortcut probe failed\n", stderr);
            result = 1;
            goto done;
        }
        if (state == 3) {
            goto done;
        }
    }
    fprintf(stderr, "generic shortcut did not open (state %u)\n", state);
    result = 1;

done:
    unregister_client();
    dlclose(library);
    return result;
}

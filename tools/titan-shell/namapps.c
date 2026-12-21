/* namapps: see namapps.h. */
#define _GNU_SOURCE
#include "namapps.h"
#include <dlfcn.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

/* LIBNAM_APP_SendCommand(0x106, request): process control by app name. */
#define NAM_CMD_PROCESS_CONTROL 0x106u
#define NAM_OPERATION_SWITCH_ON 2u

struct process_control {
    char app[40];
    char argument[8192];
    uint32_t operation;
    uint32_t reserved[3];
};
_Static_assert(offsetof(struct process_control, operation) == 0x2028, "NAM operation offset");
_Static_assert(sizeof(struct process_control) == 0x2038, "NAM control request size");

static int (*nam_probe)(const char *, void *);
static int (*nam_send)(unsigned int, void *);

int namapps_init(const char *libnam_path, const char *libnpc_path)
{
    if (nam_probe && nam_send)
        return 0;
    if (libnpc_path && !dlopen(libnpc_path, RTLD_NOW | RTLD_GLOBAL)) {
        fprintf(stderr, "[namapps] %s\n", dlerror());
        return -1;
    }
    void *nam = dlopen(libnam_path ? libnam_path : "libnam.so", RTLD_NOW | RTLD_LOCAL);
    if (!nam) {
        fprintf(stderr, "[namapps] %s\n", dlerror());
        return -1;
    }
    nam_probe = (int (*)(const char *, void *))dlsym(nam, "LIBNAM_APP_ProbeProcess");
    nam_send = (int (*)(unsigned int, void *))dlsym(nam, "LIBNAM_APP_SendCommand");
    return nam_probe && nam_send ? 0 : -1;
}

int namapps_probe(const char *app, uint32_t *pid, uint32_t *state)
{
    if (!nam_probe || !app)
        return -1;
    uint32_t response[4] = { 0, 0, 0, 0 };
    int rc = nam_probe(app, response);
    if (pid) *pid = response[0];
    if (state) *state = response[1];
    return rc;
}

int namapps_switch_on(const char *app, const char *argument)
{
    static struct process_control request; /* 8 KiB: keep it off the stack */
    if (!nam_send || !app || strlen(app) >= sizeof request.app)
        return -1;
    if (argument && strlen(argument) >= sizeof request.argument)
        return -1;
    memset(&request, 0, sizeof request);
    strcpy(request.app, app);
    if (argument)
        strcpy(request.argument, argument);
    request.operation = NAM_OPERATION_SWITCH_ON;
    return nam_send(NAM_CMD_PROCESS_CONTROL, &request);
}

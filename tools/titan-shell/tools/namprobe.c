/* namprobe: ask the TV's app manager for the pid and state of apps by their nvt.app.ini name.
 * Read-only: registers a temporary client with libnam, calls LIBNAM_APP_ProbeProcess for each
 * name given, unregisters.  Usage: namprobe NAME...
 * (Interface as documented in docs/research/60 of philips-titanos-tools; callback order as in
 * wpebackend-titan/input/namkeys.c, which is the one seen working on this TV.) */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>

typedef struct {
    int32_t (*sendCommand)(uint32_t, void *, int32_t);
    int32_t (*getParameter)(uint32_t, void *);
    int32_t (*setParameter)(uint32_t, void *);
} nam_app_cb;

static int32_t on_send(uint32_t c, void *p, int32_t t) { (void)c; (void)p; (void)t; return 0; }
static int32_t on_param(uint32_t c, void *p) { (void)c; (void)p; return 0; }

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: %s NAME...\n", argv[0]); return 2; }
    if (!dlopen("/mtd_apexe/board/lib/nlib/libnpc.so", RTLD_NOW | RTLD_GLOBAL)) { fprintf(stderr, "%s\n", dlerror()); return 1; }
    void *nam = dlopen("/mtd_apexe/board/lib/nlib/libnam.so", RTLD_NOW | RTLD_LOCAL);
    if (!nam) { fprintf(stderr, "%s\n", dlerror()); return 1; }
    int (*reg)(const char *, nam_app_cb) = (int (*)(const char *, nam_app_cb))dlsym(nam, "LIBNAM_APP_Register");
    int (*unreg)(void) = (int (*)(void))dlsym(nam, "LIBNAM_APP_Unregister");
    int (*probe)(const char *, void *) = (int (*)(const char *, void *))dlsym(nam, "LIBNAM_APP_ProbeProcess");
    const char *(*version)(void) = (const char *(*)(void))dlsym(nam, "LIBNAM_GetVersion");
    if (!reg || !unreg || !probe) { fprintf(stderr, "libnam lacks the expected exports\n"); return 1; }
    if (version) printf("NAM version: %s\n", version());
    char name[64];
    snprintf(name, sizeof name, "TITAN.PROBE.%ld", (long)getpid());
    nam_app_cb cb = { on_send, on_param, on_param };
    int rc = reg(name, cb);
    if (rc != 0) { fprintf(stderr, "register failed: %d\n", rc); return 1; }
    for (int i = 1; i < argc; i++) {
        uint32_t response[4] = { 0, 0, 0, 0 };
        rc = probe(argv[i], response);
        printf("%-14s rc=%d pid=%u state=%u (%u %u)\n", argv[i], rc, response[0], response[1], response[2], response[3]);
    }
    unreg();
    return 0;
}

/*
 * evp_hook.c — fail-safe LD_PRELOAD trace hook for the Titan OS framework-daemon.
 *
 * Purpose (authorized research on the author's own 50PUS7810/12, TPN256E):
 *   Observe, at runtime, which key operations the TV's main orchestration
 *   daemon performs in NORMAL world (OpenSSL EVP, i.e. recoverable from
 *   process memory) versus which it delegates to the SECURE world (OP-TEE,
 *   via TEEC_InvokeCommand, i.e. NOT recoverable from normal-world memory).
 *   See docs/research/63-* for the method and findings.
 *
 * Design — every wrapper is fail-safe: on any error it transparently calls
 *   the real function, so interposing it into a critical daemon cannot crash
 *   it. The constructor's log fopen() may fail silently (then nothing logs).
 *
 * /proc/self/exe spoof — framework-daemon is a PIE that computes its resource
 *   base from readlink("/proc/self/exe"). When the daemon is run from a copy
 *   (e.g. bind-mounted via the stock /swdl/framework-daemon override slot),
 *   that base would be wrong and the daemon would fail to find its plugins.
 *   The readlink wrappers rewrite the /proc/self/exe result back to the
 *   canonical path so the copy behaves exactly like the original.
 *
 * Build (no cross-toolchain needed; target glibc on the TV was 2.36):
 *   zig cc -target arm-linux-gnueabihf -shared -fPIC -O2 \
 *       -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 -fno-builtin-readlink \
 *       -o evp_hook.so evp_hook.c
 *   (-D_FORTIFY_SOURCE=0 is required or glibc's readlink fortify macro
 *    swallows the readlink interposer so it never exports.)
 *
 * Deploy (reversible, no flash writes): place evp_hook.so on a writable
 *   partition, and arrange for the daemon to start with
 *   LD_PRELOAD=/path/evp_hook.so (on this TV, via a wrapper at the stock
 *   /swdl/framework-daemon override slot that execs a copy of the real
 *   binary). Remove the wrapper to revert. Log path below is device-local
 *   and contains key material — treat it as a secret and delete it after.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/types.h>
#include <string.h>

#define LOG_PATH "/mtd_rwarea/apdat/evp_trace.log"
static const char *CANON = "/mtd_apexe/board/mframework/tvfw/core/framework-daemon";

static pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;
static FILE *LG = 0;

__attribute__((constructor))
static void init(void){
    LG = fopen(LOG_PATH, "a");
    if(!LG) return;                 /* fail-safe: no log, wrappers still pass through */
    setvbuf(LG, 0, _IOLBF, 0);
    char c[64] = {0};
    FILE *f = fopen("/proc/self/comm", "r");
    if(f){ char *ignore = fgets(c, sizeof c, f); (void)ignore; fclose(f); }
    fprintf(LG, "[%ld] hook loaded pid=%d comm=%s", (long)time(0), getpid(), c);
}

static void dump(const char *t, const unsigned char *p, int n){
    if(!LG) return;
    pthread_mutex_lock(&mtx);
    fprintf(LG, "  %s[%d]=", t, n);
    if(p && n > 0){ for(int i = 0; i < n; i++) fprintf(LG, "%02x", p[i]); }
    else fprintf(LG, "<null>");
    fprintf(LG, "\n");
    pthread_mutex_unlock(&mtx);
}

/* --- OpenSSL EVP (normal-world crypto) --- */
typedef int (*t_init)(void*, const void*, void*, const unsigned char*, const unsigned char*);
int EVP_DecryptInit_ex(void *c, const void *ci, void *im, const unsigned char *key, const unsigned char *iv){
    static t_init r = 0; if(!r) r = (t_init)dlsym(RTLD_NEXT, "EVP_DecryptInit_ex");
    if(LG){ fprintf(LG, "[%ld] EVP_DecryptInit_ex\n", (long)time(0)); dump("key", key, 16); dump("iv", iv, 16); }
    return r ? r(c, ci, im, key, iv) : 0;
}
int EVP_EncryptInit_ex(void *c, const void *ci, void *im, const unsigned char *key, const unsigned char *iv){
    static t_init r = 0; if(!r) r = (t_init)dlsym(RTLD_NEXT, "EVP_EncryptInit_ex");
    if(LG){ fprintf(LG, "[%ld] EVP_EncryptInit_ex\n", (long)time(0)); dump("key", key, 16); dump("iv", iv, 16); }
    return r ? r(c, ci, im, key, iv) : 0;
}
typedef int (*t_upd)(void*, unsigned char*, int*, const unsigned char*, int);
int EVP_DecryptUpdate(void *c, unsigned char *out, int *outl, const unsigned char *in, int inl){
    static t_upd r = 0; if(!r) r = (t_upd)dlsym(RTLD_NEXT, "EVP_DecryptUpdate");
    int rv = r ? r(c, out, outl, in, inl) : 0;
    if(LG){ fprintf(LG, "[%ld] EVP_DecryptUpdate inl=%d outl=%d\n", (long)time(0), inl, outl ? *outl : -1);
            dump("in", in, inl < 48 ? inl : 48); if(out && outl) dump("out", out, (*outl < 64) ? *outl : 64); }
    return rv;
}

/* --- OP-TEE client (secure-world crossing): log the command id only --- */
typedef unsigned int (*t_teec)(void*, unsigned int, void*, unsigned int*);
unsigned int TEEC_InvokeCommand(void *s, unsigned int cmd, void *op, unsigned int *eo){
    static t_teec r = 0; if(!r) r = (t_teec)dlsym(RTLD_NEXT, "TEEC_InvokeCommand");
    if(LG) fprintf(LG, "[%ld] TEEC_InvokeCommand cmd=0x%x\n", (long)time(0), cmd);
    return r ? r(s, cmd, op, eo) : 0xFFFF0006;
}

/* --- /proc/self/exe spoof: keep the daemon's resource base canonical --- */
typedef ssize_t (*t_rl)(const char*, char*, size_t);
ssize_t readlink(const char *p, char *b, size_t n){
    static t_rl r = 0; if(!r) r = (t_rl)dlsym(RTLD_NEXT, "readlink");
    if(p && strcmp(p, "/proc/self/exe") == 0){
        size_t L = strlen(CANON); if(L > n) L = n; memcpy(b, CANON, L);
        if(LG) fprintf(LG, "[%ld] readlink(/proc/self/exe) spoofed -> %s\n", (long)time(0), CANON);
        return (ssize_t)L;
    }
    return r ? r(p, b, n) : -1;
}
typedef ssize_t (*t_rlc)(const char*, char*, size_t, size_t);
ssize_t __readlink_chk(const char *p, char *b, size_t n, size_t bl){
    static t_rlc r = 0; if(!r) r = (t_rlc)dlsym(RTLD_NEXT, "__readlink_chk");
    if(p && strcmp(p, "/proc/self/exe") == 0){
        size_t L = strlen(CANON); if(L > n) L = n; memcpy(b, CANON, L);
        if(LG) fprintf(LG, "[%ld] __readlink_chk(/proc/self/exe) spoofed\n", (long)time(0));
        return (ssize_t)L;
    }
    return r ? r(p, b, n, bl) : -1;
}

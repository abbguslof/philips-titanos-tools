/* egl-shim.c — LD_PRELOAD diagnostic shim.
 * Logs eglInitialize, eglChooseConfig, eglCreateContext, eglCreateWindowSurface,
 * eglMakeCurrent, eglSwapBuffers, wl_egl_window_create with args, return, error, tid.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <dlfcn.h>
#include <unistd.h>
#include <sys/syscall.h>

typedef void *EGLDisplay;
typedef void *EGLContext;
typedef void *EGLSurface;
typedef void *EGLConfig;
typedef int   EGLint;
typedef unsigned int EGLBoolean;
typedef intptr_t EGLNativeDisplayType;
typedef void *EGLNativeWindowType;
typedef struct wl_surface wl_surface;
typedef struct wl_egl_window wl_egl_window;

static int log_fd = -1;
static FILE *log_fp = NULL;

static void log_init(void) {
    if (log_fp) return;
    const char *p = getenv("EGL_SHIM_LOG");
    if (!p) p = "/tmp/egl-shim.log";
    log_fp = fopen(p, "a");
    if (log_fp) setbuf(log_fp, NULL);
}

static long my_tid(void) { return syscall(SYS_gettid); }

#define LOG(fmt, ...) do { log_init(); if (log_fp) fprintf(log_fp, "[%ld] " fmt "\n", my_tid(), ##__VA_ARGS__); } while(0)

static void *real_sym(const char *name) {
    static void *(*rtld_next)(void*, const char*) = NULL;
    void *h = RTLD_NEXT;
    void *s = dlsym(h, name);
    (void)rtld_next;
    return s;
}

EGLBoolean eglInitialize(EGLDisplay dpy, EGLint *major, EGLint *minor) {
    static EGLBoolean (*real)(EGLDisplay, EGLint*, EGLint*) = NULL;
    if (!real) real = real_sym("eglInitialize");
    EGLBoolean r = real(dpy, major, minor);
    EGLint err = 0;
    static EGLint (*ege)(void) = NULL;
    if (!ege) ege = real_sym("eglGetError");
    if (ege) err = ege();
    LOG("eglInitialize(dpy=%p) = %u  EGL %d.%d  err=0x%x",
        dpy, r, major?*major:0, minor?*minor:0, err);
    return r;
}

EGLBoolean eglChooseConfig(EGLDisplay dpy, const EGLint *attr,
    EGLConfig *cfgs, EGLint ncfg, EGLint *actual) {
    static EGLBoolean (*real)(EGLDisplay,const EGLint*,EGLConfig*,EGLint,EGLint*) = NULL;
    if (!real) real = real_sym("eglChooseConfig");
    EGLBoolean r = real(dpy, attr, cfgs, ncfg, actual);
    EGLint err = 0;
    static EGLint (*ege)(void) = NULL;
    if (!ege) ege = real_sym("eglGetError");
    if (ege) err = ege();
    /* dump attribs — list ends at EGL_NONE (0x3038) */
    char buf[512]; int off = 0;
    if (attr) {
        for (int i = 0; attr[i] != 0x3038 && i < 60; i += 2) {
            off += snprintf(buf+off, sizeof(buf)-off, "0x%x=%d ", attr[i], attr[i+1]);
            if (off > 480) break;
        }
    } else buf[0] = 0;
    LOG("eglChooseConfig(dpy=%p attr=[%s]) = %u  n=%d  err=0x%x",
        dpy, buf, r, actual?*actual:0, err);
    return r;
}

EGLContext eglCreateContext(EGLDisplay dpy, EGLConfig cfg, EGLContext share,
    const EGLint *attr) {
    static EGLContext (*real)(EGLDisplay,EGLConfig,EGLContext,const EGLint*) = NULL;
    if (!real) real = real_sym("eglCreateContext");
    EGLContext r = real(dpy, cfg, share, attr);
    EGLint err = 0;
    static EGLint (*ege)(void) = NULL;
    if (!ege) ege = real_sym("eglGetError");
    if (ege) err = ege();
    char buf[256]; int off = 0;
    if (attr) {
        for (int i = 0; attr[i] != 0x3038 && i < 30; i += 2)
            off += snprintf(buf+off, sizeof(buf)-off, "0x%x=%d ", attr[i], attr[i+1]);
    } else buf[0] = 0;
    LOG("eglCreateContext(dpy=%p cfg=%p share=%p attr=[%s]) = %p  err=0x%x",
        dpy, cfg, share, buf, r, err);
    return r;
}

EGLSurface eglCreateWindowSurface(EGLDisplay dpy, EGLConfig cfg,
    EGLNativeWindowType win, const EGLint *attr) {
    static EGLSurface (*real)(EGLDisplay,EGLConfig,EGLNativeWindowType,const EGLint*) = NULL;
    if (!real) real = real_sym("eglCreateWindowSurface");
    EGLSurface r = real(dpy, cfg, win, attr);
    EGLint err = 0;
    static EGLint (*ege)(void) = NULL;
    if (!ege) ege = real_sym("eglGetError");
    if (ege) err = ege();
    LOG("eglCreateWindowSurface(dpy=%p cfg=%p win=%p) = %p  err=0x%x",
        dpy, cfg, win, r, err);
    return r;
}

EGLBoolean eglMakeCurrent(EGLDisplay dpy, EGLSurface draw, EGLSurface read,
    EGLContext ctx) {
    static EGLBoolean (*real)(EGLDisplay,EGLSurface,EGLSurface,EGLContext) = NULL;
    if (!real) real = real_sym("eglMakeCurrent");
    EGLBoolean r = real(dpy, draw, read, ctx);
    EGLint err = 0;
    static EGLint (*ege)(void) = NULL;
    if (!ege) ege = real_sym("eglGetError");
    if (ege) err = ege();
    LOG("eglMakeCurrent(dpy=%p draw=%p read=%p ctx=%p) = %u  err=0x%x",
        dpy, draw, read, ctx, r, err);
    return r;
}

EGLBoolean eglSwapBuffers(EGLDisplay dpy, EGLSurface surf) {
    static EGLBoolean (*real)(EGLDisplay,EGLSurface) = NULL;
    if (!real) real = real_sym("eglSwapBuffers");
    EGLBoolean r = real(dpy, surf);
    EGLint err = 0;
    static EGLint (*ege)(void) = NULL;
    if (!ege) ege = real_sym("eglGetError");
    if (ege) err = ege();
    LOG("eglSwapBuffers(dpy=%p surf=%p) = %u  err=0x%x", dpy, surf, r, err);
    return r;
}

wl_egl_window *wl_egl_window_create(wl_surface *surface, int w, int h) {
    static wl_egl_window *(*real)(wl_surface*, int, int) = NULL;
    if (!real) real = real_sym("wl_egl_window_create");
    wl_egl_window *r = real ? real(surface, w, h) : NULL;
    LOG("wl_egl_window_create(surface=%p w=%d h=%d) = %p", surface, w, h, r);
    return r;
}

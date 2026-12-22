/* mali-egl-probe — isolate TV Mali EGL init from WPE.
 *
 * All symbols are resolved with dlopen/dlsym so the binary only needs libc.
 * Modes:
 *   default              eglGetDisplay(EGL_DEFAULT_DISPLAY)
 *   wl                   wl_display_connect(NULL) -> eglGetDisplay(wl_display)
 *   platform             eglGetPlatformDisplayEXT(EGL_PLATFORM_WAYLAND_KHR, wl_display)
 *   platform-default     eglGetPlatformDisplayEXT(EGL_PLATFORM_WAYLAND_KHR, NULL)
 *
 * Usage: mali-egl-probe [mode] [egl-lib-name]
 * Prints which libEGL/libmali/libwayland files were actually mapped.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>

typedef void *EGLDisplay;
typedef void *EGLSurface;
typedef void *EGLContext;
typedef void *EGLConfig;
typedef unsigned int EGLBoolean;
typedef int EGLInt;
typedef unsigned int EGLenum;
typedef void (*__eglMustCastToProperFunctionPointerType)(void);

typedef EGLDisplay (*PFNEGLGETDISPLAY)(void *);
typedef EGLBoolean (*PFNEGLINITIALIZE)(EGLDisplay, EGLInt *, EGLInt *);
typedef EGLBoolean (*PFNEGLTERMINATE)(EGLDisplay);
typedef const char *(*PFNEGLQUERYSTRING)(EGLDisplay, EGLInt);
typedef EGLInt (*PFNEGLGETERROR)(void);
typedef __eglMustCastToProperFunctionPointerType (*PFNEGLGETPROCADDRESS)(const char *);
typedef EGLDisplay (*PFNEGLGETPLATFORMDISPLAYEXT)(EGLenum, void *, const void *);
typedef struct wl_display *(*PFNWLDISPLAYCONNECT)(const char *);
typedef void (*PFNWLDISPLAYDISCONNECT)(struct wl_display *);

#define EGL_DEFAULT_DISPLAY ((void *)0)
#define EGL_NO_DISPLAY ((EGLDisplay)0)
#define EGL_NO_DISPLAY_PTR ((void *)0)
#define EGL_EXTENSIONS 0x3055
#define EGL_VENDOR 0x3053
#define EGL_VERSION 0x3054
#define EGL_PLATFORM_WAYLAND_KHR 0x31D8

static void dump_maps(void) {
    FILE *f = fopen("/proc/self/maps", "r");
    if (!f) return;
    char line[512];
    char seen[32][256];
    int nseen = 0;
    while (fgets(line, sizeof line, f)) {
        if (!strstr(line, "libEGL") && !strstr(line, "libGLES") &&
            !strstr(line, "libmali") && !strstr(line, "libwayland"))
            continue;
        char *p = strchr(line, '/');
        if (!p) continue;
        char *e = strchr(p, '\n');
        if (e) *e = 0;
        int dup = 0;
        for (int i = 0; i < nseen; i++)
            if (!strcmp(seen[i], p)) { dup = 1; break; }
        if (!dup && nseen < 32) {
            strncpy(seen[nseen], p, sizeof(seen[0]) - 1);
            seen[nseen][sizeof(seen[0]) - 1] = 0;
            nseen++;
            printf("  mapped: %s\n", p);
        }
    }
    fclose(f);
}

static void dump_error(PFNEGLGETERROR get_error, const char *where) {
    EGLInt err = get_error ? get_error() : -1;
    printf("  eglGetError(%s) = 0x%04x\n", where, err);
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    const char *mode = argc > 1 ? argv[1] : "wl";
    const char *egl_name = argc > 2 ? argv[2] : "libEGL.so";
    printf("=== mali-egl-probe mode=%s egl=%s ===\n", mode, egl_name);
    printf("  env: MALI_EGL_PLATFORM=%s MALI_WAYLAND_WIDTH=%s MALI_WAYLAND_HEIGHT=%s "
           "MALI_WAYLAND_ORDER=%s WAYLAND_DISPLAY=%s XDG_RUNTIME_DIR=%s\n",
           getenv("MALI_EGL_PLATFORM") ?: "(unset)",
           getenv("MALI_WAYLAND_WIDTH") ?: "(unset)",
           getenv("MALI_WAYLAND_HEIGHT") ?: "(unset)",
           getenv("MALI_WAYLAND_ORDER") ?: "(unset)",
           getenv("WAYLAND_DISPLAY") ?: "(unset)",
           getenv("XDG_RUNTIME_DIR") ?: "(unset)");

    void *wlh = dlopen("libwayland-client.so.0", RTLD_NOW | RTLD_GLOBAL);
    if (!wlh) { printf("FATAL wl: %s\n", dlerror()); return 1; }
    void *egh = dlopen(egl_name, RTLD_NOW | RTLD_GLOBAL);
    if (!egh && !strcmp(egl_name, "libEGL.so"))
        egh = dlopen("libEGL.so.1", RTLD_NOW | RTLD_GLOBAL);
    if (!egh) { printf("FATAL egl: %s\n", dlerror()); return 1; }
    printf("\n[mapped libs]\n");
    dump_maps();

    PFNWLDISPLAYCONNECT wl_connect = (PFNWLDISPLAYCONNECT)dlsym(wlh, "wl_display_connect");
    PFNWLDISPLAYDISCONNECT wl_disconnect = (PFNWLDISPLAYDISCONNECT)dlsym(wlh, "wl_display_disconnect");
    PFNEGLGETDISPLAY egl_get_display = (PFNEGLGETDISPLAY)dlsym(egh, "eglGetDisplay");
    PFNEGLINITIALIZE egl_initialize = (PFNEGLINITIALIZE)dlsym(egh, "eglInitialize");
    PFNEGLTERMINATE egl_terminate = (PFNEGLTERMINATE)dlsym(egh, "eglTerminate");
    PFNEGLQUERYSTRING egl_query_string = (PFNEGLQUERYSTRING)dlsym(egh, "eglQueryString");
    PFNEGLGETERROR egl_get_error = (PFNEGLGETERROR)dlsym(egh, "eglGetError");
    PFNEGLGETPROCADDRESS egl_get_proc = (PFNEGLGETPROCADDRESS)dlsym(egh, "eglGetProcAddress");

    if (!egl_get_display || !egl_initialize || !egl_query_string) {
        printf("FATAL: missing core EGL symbols\n");
        return 2;
    }

    const char *client_ext = egl_query_string ? egl_query_string(EGL_NO_DISPLAY, EGL_EXTENSIONS) : NULL;
    printf("\n[client extensions] %s\n", client_ext ? client_ext : "(null)");

    struct wl_display *wl = NULL;
    EGLDisplay dpy = EGL_NO_DISPLAY;

    if (!strcmp(mode, "default")) {
        dpy = egl_get_display(EGL_DEFAULT_DISPLAY);
    } else if (!strcmp(mode, "wl")) {
        wl = wl_connect ? wl_connect(NULL) : NULL;
        printf("\n[wl_display_connect(NULL)] = %p\n", (void *)wl);
        if (!wl) return 3;
        dpy = egl_get_display((void *)wl);
    } else if (!strcmp(mode, "platform") || !strcmp(mode, "platform-default")) {
        PFNEGLGETPLATFORMDISPLAYEXT get_platform = egl_get_proc
            ? (PFNEGLGETPLATFORMDISPLAYEXT)egl_get_proc("eglGetPlatformDisplayEXT") : NULL;
        printf("\n[eglGetPlatformDisplayEXT] = %p\n", (void *)get_platform);
        if (!get_platform) return 4;
        void *native = NULL;
        if (!strcmp(mode, "platform")) {
            wl = wl_connect ? wl_connect(NULL) : NULL;
            printf("[wl_display_connect(NULL)] = %p\n", (void *)wl);
            if (!wl) return 3;
            native = (void *)wl;
        }
        dpy = get_platform(EGL_PLATFORM_WAYLAND_KHR, native, NULL);
    } else {
        printf("unknown mode\n");
        return 5;
    }

    printf("\n[eglGetDisplay] = %p\n", (void *)dpy);
    dump_error(egl_get_error, "after eglGetDisplay");

    if (dpy != EGL_NO_DISPLAY) {
        EGLInt major = -1, minor = -1;
        printf("\n[eglInitialize]\n");
        EGLBoolean ok = egl_initialize(dpy, &major, &minor);
        printf("  result=%u major=%d minor=%d\n", ok, major, minor);
        dump_error(egl_get_error, "after eglInitialize");
        if (ok) {
            const char *vendor = egl_query_string(dpy, EGL_VENDOR);
            const char *version = egl_query_string(dpy, EGL_VERSION);
            const char *ext = egl_query_string(dpy, EGL_EXTENSIONS);
            printf("  vendor=%s\n  version=%s\n  extensions=%s\n",
                   vendor ? vendor : "(null)", version ? version : "(null)",
                   ext ? ext : "(null)");
            if (egl_terminate) egl_terminate(dpy);
        }
    }

    if (wl && wl_disconnect) wl_disconnect(wl);
    printf("\n[mapped libs at exit]\n");
    dump_maps();
    printf("[done]\n");
    return 0;
}

/* titan-shell-render — M3.3 EGL path.
 *
 * Progression: unshare mount ns → bind-mount tarball libexec/lib/share → dlopen stack →
 * wl_display_connect(stock-weston) → eglGetDisplay → eglInitialize →
 * wpe_loader_init → wpe_fdo_initialize_for_egl_display(egl) →
 * wpe_view_backend_exportable_fdo_egl_create (with EGL client) →
 * webkit_web_view_backend_new → webkit_web_view_new_with_context → load_uri →
 * GMainLoop → report first EGL frame + memory.
 *
 * EGL mode (not SHM) because Mali/ImplEGL on the private compositor commits
 * wl_buffer/dmabuf; SHM-only client NULL-calls export_buffer_resource and crashes.
 */

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <dlfcn.h>
#include <sched.h>
#include <sys/mount.h>
#include <errno.h>

/* Opaque types */
typedef void GMainLoop;
typedef void GMainContext;
typedef void WebKitWebContext;
typedef void WebKitWebView;
typedef void WebKitWebViewBackend;
typedef void wpe_view_backend;
typedef void wpe_view_backend_exportable_fdo;
typedef void wpe_fdo_shm_exported_buffer;
typedef void wpe_fdo_egl_exported_image;
typedef void wl_display;
typedef void wl_shm_buffer;

/* EGL types — opaque pointers; we never touch internals */
typedef void *EGLDisplay;
typedef void *EGLImage;
typedef int EGLint;
typedef unsigned int EGLBoolean;
typedef intptr_t EGLNativeDisplayType;
#define EGL_NO_DISPLAY ((EGLDisplay)0)
#define EGL_DEFAULT_DISPLAY ((EGLNativeDisplayType)0)

/* Activity-state bits from libwpe/view-backend.h (enum wpe_view_activity_state).
 * Earlier M3.2 code had these shifted by one — the view object instantiated
 * fine but IsVisible was never actually set in WebKit, so DACG kept painting
 * suspended and no frame was ever committed. Verified against libwpe 1.14.0. */
#define WPE_VIEW_ACTIVITY_STATE_VISIBLE   (1U << 0)
#define WPE_VIEW_ACTIVITY_STATE_FOCUSED   (1U << 1)
#define WPE_VIEW_ACTIVITY_STATE_IN_WINDOW (1U << 2)

/* Glib / WPE / WebKit function pointers */
static GMainLoop*  (*g_main_loop_new)(GMainContext*, int) = NULL;
static void        (*g_main_loop_run)(GMainLoop*) = NULL;
static void        (*g_main_loop_quit)(GMainLoop*) = NULL;
static void        (*g_main_loop_unref)(GMainLoop*) = NULL;
static unsigned    (*g_timeout_add)(unsigned, int (*)(void*), void*) = NULL;

/* Wayland + EGL */
static wl_display* (*wl_display_connect)(const char *name) = NULL;

static EGLDisplay (*eglGetDisplay)(EGLNativeDisplayType) = NULL;
static EGLBoolean (*eglInitialize)(EGLDisplay, EGLint *major, EGLint *minor) = NULL;
static EGLint     (*eglGetError)(void) = NULL;
static const char* (*eglQueryString)(EGLDisplay, EGLint name) = NULL;
#define EGL_VERSION       0x3054
#define EGL_VENDOR        0x3053
#define EGL_EXTENSIONS    0x3055

static int         (*wpe_loader_init)(const char *) = NULL;
static int         (*wpe_fdo_initialize_for_egl_display)(EGLDisplay) = NULL;
static int         (*wpe_fdo_initialize_shm)(void) = NULL;
static wpe_view_backend_exportable_fdo* (*wpe_view_backend_exportable_fdo_create)(
    void *client, void *userdata, uint32_t width, uint32_t height) = NULL;
static void        (*wpe_view_backend_initialize)(wpe_view_backend*) = NULL;
static void        (*wpe_view_backend_dispatch_set_size)(wpe_view_backend*, uint32_t, uint32_t) = NULL;
static void        (*wpe_view_backend_dispatch_frame_displayed)(wpe_view_backend*) = NULL;

static wpe_view_backend_exportable_fdo* (*wpe_view_backend_exportable_fdo_egl_create)(
    void *client, void *userdata, uint32_t width, uint32_t height) = NULL;
static wpe_view_backend* (*wpe_view_backend_exportable_fdo_get_view_backend)(
    wpe_view_backend_exportable_fdo*) = NULL;
/* frame_complete is the generic (non-EGL) symbol even when exportable is EGL. */
static void (*wpe_view_backend_exportable_fdo_dispatch_frame_complete)(
    wpe_view_backend_exportable_fdo*) = NULL;
static void (*wpe_view_backend_exportable_fdo_egl_dispatch_release_exported_image)(
    wpe_view_backend_exportable_fdo*, wpe_fdo_egl_exported_image*) = NULL;
static void (*wpe_view_backend_exportable_fdo_egl_dispatch_release_shm_exported_buffer)(
    wpe_view_backend_exportable_fdo*, wpe_fdo_shm_exported_buffer*) = NULL;
static void (*wpe_view_backend_add_activity_state)(wpe_view_backend*, uint32_t) = NULL;
static void (*wpe_view_backend_remove_activity_state)(wpe_view_backend*, uint32_t) = NULL;

/* exported-image getters */
static EGLImage (*wpe_fdo_egl_exported_image_get_egl_image)(wpe_fdo_egl_exported_image*) = NULL;
static uint32_t (*wpe_fdo_egl_exported_image_get_width)(wpe_fdo_egl_exported_image*) = NULL;
static uint32_t (*wpe_fdo_egl_exported_image_get_height)(wpe_fdo_egl_exported_image*) = NULL;

static WebKitWebContext*     (*webkit_web_context_new)(void) = NULL;
static WebKitWebViewBackend* (*webkit_web_view_backend_new)(wpe_view_backend*, void*, void*) = NULL;
static WebKitWebView*        (*webkit_web_view_new_with_context)(WebKitWebViewBackend*, WebKitWebContext*) = NULL;
static void                  (*webkit_web_view_load_uri)(WebKitWebView*, const char*) = NULL;

/* WebKitSettings — need these to enable EME at runtime even when the build has
 * ENABLE_ENCRYPTED_MEDIA=ON + ENABLE_THUNDER=ON (the compile flag only makes
 * the code path AVAILABLE; a page's view must still opt in). */
typedef void WebKitSettings;
static WebKitSettings*       (*webkit_web_view_get_settings)(WebKitWebView*) = NULL;
static void                  (*webkit_settings_set_enable_encrypted_media)(WebKitSettings*, int) = NULL;
static void                  (*webkit_settings_set_enable_mediasource)(WebKitSettings*, int) = NULL;
static void                  (*webkit_settings_set_enable_write_console_messages_to_stdout)(WebKitSettings*, int) = NULL;
static double                (*webkit_web_view_get_estimated_load_progress)(WebKitWebView*) = NULL;
static int                   (*webkit_web_view_is_loading)(WebKitWebView*) = NULL;
static const char*           (*webkit_web_view_get_uri)(WebKitWebView*) = NULL;
static const char*           (*webkit_web_view_get_title)(WebKitWebView*) = NULL;

/* Permission-request handling (EME needs an explicit allow). */
typedef void WebKitPermissionRequest;
static void                  (*webkit_permission_request_allow)(WebKitPermissionRequest*) = NULL;
static void                  (*webkit_permission_request_deny)(WebKitPermissionRequest*) = NULL;

/* GObject signals */
typedef void (*GCallback)(void);
typedef void (*GClosureNotify)(void *, void *);
typedef unsigned long (*g_signal_connect_data_t)(void *instance, const char *signal,
    GCallback cb, void *data, GClosureNotify destroy, int flags);
static g_signal_connect_data_t g_signal_connect_data = NULL;

/* GError opaque — we only read error->message at offset 8 (domain, code, message*) */
struct GError_header { unsigned int domain; int code; char *message; };

/* State */
static GMainLoop *g_loop = NULL;
static int g_frame_count = 0;
static wpe_view_backend_exportable_fdo *g_exportable = NULL;
static wpe_view_backend *g_wbackend = NULL;
static WebKitWebView *g_view = NULL;

static const char *load_event_name(int ev) {
    switch (ev) {
        case 0: return "STARTED";
        case 1: return "REDIRECTED";
        case 2: return "COMMITTED";
        case 3: return "FINISHED";
        default: return "?";
    }
}

static int g_toggle_tick = 0;
static int visibility_toggle_cb(void *data) {
    (void)data;
    if (!g_wbackend) return 1;
    g_toggle_tick++;
    /* Two distinct phases: on odd ticks, REMOVE visible (view goes hidden).
     * On even ticks, ADD visible back. Two separate GLib iterations between
     * them so main-thread IPC dispatches each as a real change. */
    if (g_toggle_tick & 1) {
        printf("  [vis-tick %d] remove VISIBLE only (make hidden)\n", g_toggle_tick);
        if (wpe_view_backend_remove_activity_state)
            wpe_view_backend_remove_activity_state(g_wbackend, WPE_VIEW_ACTIVITY_STATE_VISIBLE);
    } else {
        printf("  [vis-tick %d] add VISIBLE back\n", g_toggle_tick);
        wpe_view_backend_add_activity_state(g_wbackend, WPE_VIEW_ACTIVITY_STATE_VISIBLE);
    }
    return 1;
}

static void on_load_changed(WebKitWebView *v, int event, void *data) {
    (void)v; (void)data;
    printf("  [load-changed] event=%d (%s)  frames=%d\n", event, load_event_name(event), g_frame_count);
    if (event == 3 /* FINISHED */ && g_timeout_add && g_wbackend) {
        g_timeout_add(3000, visibility_toggle_cb, NULL);
        printf("  [vis-tick] periodic toggles every 3000 ms\n");
    }
}

static void on_load_failed(WebKitWebView *v, int event, char *uri, void *err, void *data) {
    (void)v; (void)data;
    const char *msg = "?";
    if (err) {
        struct GError_header *ge = (struct GError_header*)err;
        if (ge->message) msg = ge->message;
    }
    printf("  [load-failed] event=%d uri=%s err=%s\n", event, uri ? uri : "?", msg);
}

static void on_web_process_terminated(WebKitWebView *v, int reason, void *data) {
    (void)v; (void)data;
    printf("  [web-process-terminated] reason=%d\n", reason);
}

static void on_title_changed(WebKitWebView *v, void *pspec, void *data) {
    (void)pspec; (void)data;
    const char *t = webkit_web_view_get_title ? webkit_web_view_get_title(v) : NULL;
    printf("  [title] %s\n", t ? t : "(null)");
}

/* WebKit's default permission-request handler denies everything except
 * pointer lock, so without a handler requestMediaKeySystemAccess rejects
 * with NotSupportedError. Allow that one request type; deny every other
 * (camera, microphone, geolocation, notifications, ...). */
typedef unsigned long GType;
static GType       (*webkit_media_key_system_permission_request_get_type)(void) = NULL;
static int         (*g_type_check_instance_is_a)(void *, GType) = NULL;
static const char* (*g_type_name)(GType) = NULL;

static int on_permission_request(WebKitWebView *v, WebKitPermissionRequest *req, void *data) {
    (void)v; (void)data;
    /* G_TYPE_FROM_INSTANCE inlined: GTypeInstance = { GTypeClass *g_class; },
     * GTypeClass = { GType g_type; ... }. Only used for the log line. */
    const char *tn = "?";
    GType t = 0;
    if (req) {
        void *g_class = *(void**)req;
        if (g_class) t = *(GType*)g_class;
    }
    if (g_type_name && t) tn = g_type_name(t);

    int is_eme = req && webkit_media_key_system_permission_request_get_type && g_type_check_instance_is_a
        && g_type_check_instance_is_a(req, webkit_media_key_system_permission_request_get_type());
    printf("  [permission-request] %s -> %s\n", tn, is_eme ? "allow" : "deny");
    if (is_eme) {
        if (webkit_permission_request_allow) webkit_permission_request_allow(req);
    } else if (webkit_permission_request_deny) {
        webkit_permission_request_deny(req);
    }
    return 1;  /* TRUE: handled, so the default handler does not run */
}

#define RESOLVE(h, name) do { name = dlsym(h, #name); if (!name) printf("  dlsym MISS %s\n", #name); } while(0)
#define RESOLVE_OPT(h, name) do { name = dlsym(h, #name); } while(0)

/* WPEBackend-fdo EGL client struct (5 slots, include/wpe/view-backend-exportable-egl.h).
 * Do NOT use the generic 7-slot wpe_view_backend_exportable_fdo_client layout here. */
struct fdo_egl_client {
    void (*export_egl_image)(void *data, EGLImage image);
    void (*export_fdo_egl_image)(void *data, wpe_fdo_egl_exported_image *image);
    void (*export_shm_buffer)(void *data, wpe_fdo_shm_exported_buffer *buf);
    void (*_wpe_reserved0)(void);
    void (*_wpe_reserved1)(void);
};

static void on_fdo_egl_image(void *data, wpe_fdo_egl_exported_image *image) {
    (void)data;
    g_frame_count++;
    if (g_frame_count == 1) {
        uint32_t w = wpe_fdo_egl_exported_image_get_width ?
            wpe_fdo_egl_exported_image_get_width(image) : 0;
        uint32_t h = wpe_fdo_egl_exported_image_get_height ?
            wpe_fdo_egl_exported_image_get_height(image) : 0;
        EGLImage img = wpe_fdo_egl_exported_image_get_egl_image ?
            wpe_fdo_egl_exported_image_get_egl_image(image) : NULL;
        printf("  [FRAME 1] fdo_egl_image: %u x %u  EGLImage=%p\n", w, h, img);
    }
    if (g_exportable && wpe_view_backend_exportable_fdo_dispatch_frame_complete)
        wpe_view_backend_exportable_fdo_dispatch_frame_complete(g_exportable);
    if (g_exportable && wpe_view_backend_exportable_fdo_egl_dispatch_release_exported_image)
        wpe_view_backend_exportable_fdo_egl_dispatch_release_exported_image(g_exportable, image);
}

static void on_shm_buffer(void *data, wpe_fdo_shm_exported_buffer *buf) {
    (void)data;
    g_frame_count++;
    if (g_frame_count == 1)
        printf("  [FRAME 1] SHM fallback buf=%p\n", buf);
    if (g_exportable && wpe_view_backend_exportable_fdo_dispatch_frame_complete)
        wpe_view_backend_exportable_fdo_dispatch_frame_complete(g_exportable);
    if (g_exportable && wpe_view_backend_exportable_fdo_egl_dispatch_release_shm_exported_buffer)
        wpe_view_backend_exportable_fdo_egl_dispatch_release_shm_exported_buffer(g_exportable, buf);
}

static int bail_on_timeout(void *data) {
    printf("  [loop] timeout, frames seen = %d, quit\n", g_frame_count);
    if (g_view) {
        double p = webkit_web_view_get_estimated_load_progress ?
            webkit_web_view_get_estimated_load_progress(g_view) : -1.0;
        int loading = webkit_web_view_is_loading ? webkit_web_view_is_loading(g_view) : -1;
        const char *u = webkit_web_view_get_uri ? webkit_web_view_get_uri(g_view) : NULL;
        printf("  [state] progress=%.3f is_loading=%d uri=%s\n", p, loading, u ? u : "(null)");
    }
    g_main_loop_quit((GMainLoop*)data);
    return 0;
}

static void print_meminfo(const char *tag) {
    FILE *f = fopen("/proc/self/status", "r");
    if (!f) return;
    char line[256];
    long vm_rss_kb = 0, vm_size_kb = 0;
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "VmRSS: %ld kB", &vm_rss_kb) == 1) continue;
        sscanf(line, "VmSize: %ld kB", &vm_size_kb);
    }
    fclose(f);
    printf("  [%s] VmRSS = %ld KiB  VmSize = %ld KiB\n", tag, vm_rss_kb, vm_size_kb);
}

int main(int argc, char **argv) {
    setbuf(stdout, NULL); setbuf(stderr, NULL);
    const char *test_url = argc > 1 ? argv[1] : "file:///tmp/titan-test.html";
    printf("=== titan-shell-render M3.2 smoke ===\n");
    print_meminfo("start");

    if (unshare(CLONE_NEWNS) != 0) {
        fprintf(stderr, "unshare failed: %s\n", strerror(errno));
    } else {
        mount(NULL, "/", NULL, MS_SLAVE | MS_REC, NULL);
        if (mount("/mtd_rwarea/apdat/titan-shell/usr/libexec", "/usr/libexec",
                  NULL, MS_BIND, NULL) != 0)
            fprintf(stderr, "bind libexec failed: %s\n", strerror(errno));
        /* Also overlay /usr/lib so child WPEWebProcess finds injected-bundle + share/ */
        if (mount("tmpfs", "/tmp/wpe-usrlib-src", "tmpfs", 0, NULL) == 0) {}
        /* simpler: bind-mount the whole tarball /usr/lib over /usr/lib. The child
         * process inherits this mount ns; our LD_LIBRARY_PATH still points to it. */
        if (mount("/mtd_rwarea/apdat/titan-shell/usr/lib", "/usr/lib",
                  NULL, MS_BIND, NULL) != 0)
            fprintf(stderr, "bind /usr/lib failed: %s\n", strerror(errno));
        if (mount("/mtd_rwarea/apdat/titan-shell/usr/share", "/usr/share",
                  NULL, MS_BIND, NULL) != 0)
            fprintf(stderr, "bind /usr/share failed: %s\n", strerror(errno));
        printf("[ns] bound tarball /usr/libexec, /usr/lib, /usr/share\n");
    }

    printf("\n[dlopen]\n");
    void *glib = dlopen("libglib-2.0.so.0", RTLD_NOW | RTLD_GLOBAL);
    void *gobj = dlopen("libgobject-2.0.so.0", RTLD_NOW | RTLD_GLOBAL);
    void *wl_c = dlopen("libwayland-client.so.0", RTLD_NOW | RTLD_GLOBAL);
    void *wl_s = dlopen("libwayland-server.so.0", RTLD_NOW | RTLD_GLOBAL);
    /* libEGL.so.1 MUST resolve via mali_shim/libEGL.so.1 symlink so libepoxy
     * inside libWPEBackend-fdo picks the same impl as us. */
    void *libegl = dlopen("libEGL.so.1", RTLD_NOW | RTLD_GLOBAL);
    void *libwpe = dlopen("libwpe-1.0.so.1", RTLD_NOW | RTLD_GLOBAL);
    void *libfdo = dlopen("libWPEBackend-fdo-1.0.so.1", RTLD_NOW | RTLD_GLOBAL);
    void *libwk  = dlopen("libWPEWebKit-1.0.so.3", RTLD_NOW | RTLD_GLOBAL);
    if (!(glib && gobj && wl_c && wl_s && libegl && libwpe && libfdo && libwk)) {
        printf("FATAL: lib missing: %s\n", dlerror()); return 1;
    }
    /* Report what was actually loaded so we can confirm mali_shim wins. */
    Dl_info di;
    if (dladdr(dlsym(libegl, "eglGetDisplay"), &di))
        printf("  libEGL.so.1 -> %s\n", di.dli_fname ? di.dli_fname : "(unknown)");
    print_meminfo("libs");

    printf("\n[dlsym]\n");
    RESOLVE(glib,  g_main_loop_new);
    RESOLVE(glib,  g_main_loop_run);
    RESOLVE(glib,  g_main_loop_quit);
    RESOLVE(glib,  g_main_loop_unref);
    RESOLVE(glib,  g_timeout_add);
    RESOLVE(wl_c,  wl_display_connect);
    RESOLVE(libegl, eglGetDisplay);
    RESOLVE(libegl, eglInitialize);
    RESOLVE(libegl, eglGetError);
    RESOLVE_OPT(libegl, eglQueryString);
    RESOLVE(libwpe, wpe_loader_init);
    RESOLVE(libwpe, wpe_view_backend_add_activity_state);
    RESOLVE_OPT(libwpe, wpe_view_backend_remove_activity_state);
    RESOLVE_OPT(libwpe, wpe_view_backend_initialize);
    RESOLVE_OPT(libwpe, wpe_view_backend_dispatch_set_size);
    RESOLVE_OPT(libwpe, wpe_view_backend_dispatch_frame_displayed);
    RESOLVE(libfdo, wpe_fdo_initialize_for_egl_display);
    RESOLVE_OPT(libfdo, wpe_fdo_initialize_shm);
    RESOLVE_OPT(libfdo, wpe_view_backend_exportable_fdo_create);
    RESOLVE(libfdo, wpe_view_backend_exportable_fdo_egl_create);
    RESOLVE(libfdo, wpe_view_backend_exportable_fdo_get_view_backend);
    RESOLVE(libfdo, wpe_view_backend_exportable_fdo_dispatch_frame_complete);
    RESOLVE(libfdo, wpe_view_backend_exportable_fdo_egl_dispatch_release_exported_image);
    RESOLVE(libfdo, wpe_view_backend_exportable_fdo_egl_dispatch_release_shm_exported_buffer);
    RESOLVE(libfdo, wpe_fdo_egl_exported_image_get_egl_image);
    RESOLVE(libfdo, wpe_fdo_egl_exported_image_get_width);
    RESOLVE(libfdo, wpe_fdo_egl_exported_image_get_height);
    RESOLVE(libwk,  webkit_web_context_new);
    RESOLVE(libwk,  webkit_web_view_backend_new);
    RESOLVE(libwk,  webkit_web_view_new_with_context);
    RESOLVE(libwk,  webkit_web_view_load_uri);
    RESOLVE_OPT(libwk, webkit_web_view_get_settings);
    RESOLVE_OPT(libwk, webkit_settings_set_enable_encrypted_media);
    RESOLVE_OPT(libwk, webkit_settings_set_enable_mediasource);
    RESOLVE_OPT(libwk, webkit_settings_set_enable_write_console_messages_to_stdout);
    RESOLVE_OPT(libwk, webkit_web_view_get_estimated_load_progress);
    RESOLVE_OPT(libwk, webkit_web_view_is_loading);
    RESOLVE_OPT(libwk, webkit_web_view_get_uri);
    RESOLVE_OPT(libwk, webkit_web_view_get_title);
    RESOLVE_OPT(libwk, webkit_permission_request_allow);
    RESOLVE_OPT(libwk, webkit_permission_request_deny);
    g_signal_connect_data = (g_signal_connect_data_t)dlsym(gobj, "g_signal_connect_data");
    if (!g_signal_connect_data) printf("  dlsym MISS g_signal_connect_data\n");
    g_type_name = (const char* (*)(GType))dlsym(gobj, "g_type_name");
    g_type_check_instance_is_a = (int (*)(void*, GType))dlsym(gobj, "g_type_check_instance_is_a");
    RESOLVE_OPT(libwk, webkit_media_key_system_permission_request_get_type);

    if (!(wl_display_connect && eglGetDisplay && eglInitialize
          && wpe_loader_init && wpe_fdo_initialize_for_egl_display
          && wpe_view_backend_exportable_fdo_egl_create
          && wpe_view_backend_exportable_fdo_get_view_backend
          && wpe_view_backend_add_activity_state
          && webkit_web_context_new && webkit_web_view_backend_new
          && webkit_web_view_new_with_context && webkit_web_view_load_uri)) {
        printf("FATAL: missing symbol\n"); return 2;
    }

    int shm_mode = getenv("TITAN_RENDER_SHM") && atoi(getenv("TITAN_RENDER_SHM")) ? 1 : 0;
    printf("  [mode] %s\n", shm_mode ? "SHM (Mesa-swrast test)" : "EGL (Mali)");

    printf("\n[wayland+egl]\n");
    wl_display *disp = wl_display_connect(NULL);
    printf("  wl_display_connect(NULL) = %p   (stock Weston at WAYLAND_DISPLAY)\n", disp);
    if (!disp && !shm_mode) { printf("FATAL: cannot reach stock Weston\n"); return 3; }

    /* S1(c) experiment: scramble WAYLAND_DISPLAY so WPEWebProcess cannot pick up
     * stock Weston via inherited env. The child must use the socketpair fd
     * that WPEBackend-fdo hands it via WPEWebProcess argv[2]. */
    setenv("WAYLAND_DISPLAY", "nonexistent-wpe", 1);
    printf("  [env] WAYLAND_DISPLAY now = nonexistent-wpe (for child spawn)\n");

    EGLDisplay egl = EGL_NO_DISPLAY;
    EGLint major = 0, minor = 0;
    if (!shm_mode) {
        egl = eglGetDisplay((EGLNativeDisplayType)disp);
        printf("  eglGetDisplay(disp) = %p\n", egl);
        if (egl == EGL_NO_DISPLAY) {
            printf("FATAL: eglGetDisplay returned EGL_NO_DISPLAY (err=0x%x)\n",
                   eglGetError ? eglGetError() : 0);
            return 4;
        }

        EGLBoolean ok = eglInitialize(egl, &major, &minor);
        printf("  eglInitialize(egl) = %u   EGL %d.%d  (err=0x%x)\n",
               ok, major, minor, eglGetError ? eglGetError() : 0);
        if (!ok) {
            printf("FATAL: eglInitialize failed\n"); return 5;
        }
    } else {
        printf("  [shm] skipping eglGetDisplay/eglInitialize in parent\n");
    }
    if (!shm_mode && eglQueryString) {
        const char *vendor = eglQueryString(egl, EGL_VENDOR);
        const char *version = eglQueryString(egl, EGL_VERSION);
        const char *exts = eglQueryString(egl, EGL_EXTENSIONS);
        printf("  EGL vendor = %s\n", vendor ? vendor : "(null)");
        printf("  EGL version = %s\n", version ? version : "(null)");
        if (exts) {
            printf("  EGL extensions = %s\n", exts);
            printf("  has EGL_WL_bind_wayland_display: %s\n",
                strstr(exts, "EGL_WL_bind_wayland_display") ? "YES" : "NO");
            printf("  has EGL_EXT_image_dma_buf_import: %s\n",
                strstr(exts, "EGL_EXT_image_dma_buf_import") ? "YES" : "NO");
            printf("  has EGL_EXT_image_dma_buf_import_modifiers: %s\n",
                strstr(exts, "EGL_EXT_image_dma_buf_import_modifiers") ? "YES" : "NO");
        }
    }

    printf("\n[wpe init]\n");
    int r = wpe_loader_init("libWPEBackend-fdo-1.0.so.1");
    printf("  wpe_loader_init = %d\n", r);

    if (shm_mode) {
        if (!wpe_fdo_initialize_shm || !wpe_view_backend_exportable_fdo_create) {
            printf("FATAL: SHM symbols missing\n"); return 7;
        }
        int sh = wpe_fdo_initialize_shm();
        printf("  wpe_fdo_initialize_shm() = %d\n", sh);
        /* Generic 5-slot wpe_view_backend_exportable_fdo_client (view-backend-exportable.h):
         * {export_buffer_resource, export_dmabuf_resource, export_shm_buffer,
         *  reserved0, reserved1} */
        struct generic_client {
            void (*export_buffer_resource)(void *, void *);
            void (*export_dmabuf_resource)(void *, void *);
            void (*export_shm_buffer)(void *, wpe_fdo_shm_exported_buffer *);
            void (*_wpe_reserved0)(void);
            void (*_wpe_reserved1)(void);
        };
        static struct generic_client g5 = {0};
        g5.export_shm_buffer = on_shm_buffer;
        g_exportable = wpe_view_backend_exportable_fdo_create(&g5, NULL, 1280, 720);
        printf("  wpe_view_backend_exportable_fdo_create = %p\n", g_exportable);
    } else {
        int fdo_ok = wpe_fdo_initialize_for_egl_display(egl);
        printf("  wpe_fdo_initialize_for_egl_display(egl) = %d\n", fdo_ok);
        if (!fdo_ok) { printf("FATAL: wpe_fdo_initialize_for_egl_display failed\n"); return 7; }

        struct fdo_egl_client client = {
            .export_egl_image = NULL,
            .export_fdo_egl_image = on_fdo_egl_image,
            .export_shm_buffer = on_shm_buffer,
            ._wpe_reserved0 = NULL, ._wpe_reserved1 = NULL
        };
        g_exportable = wpe_view_backend_exportable_fdo_egl_create(&client, NULL, 1280, 720);
        printf("  wpe_view_backend_exportable_fdo_egl_create = %p\n", g_exportable);
    }
    if (!g_exportable) { printf("FATAL\n"); return 6; }

    wpe_view_backend *wbackend = wpe_view_backend_exportable_fdo_get_view_backend(g_exportable);
    g_wbackend = wbackend;
    printf("  wpe_view_backend_exportable_fdo_get_view_backend = %p\n", wbackend);

    wpe_view_backend_add_activity_state(wbackend,
        WPE_VIEW_ACTIVITY_STATE_VISIBLE | WPE_VIEW_ACTIVITY_STATE_FOCUSED
        | WPE_VIEW_ACTIVITY_STATE_IN_WINDOW);
    printf("  added activity state\n");

    /* NOTE: wpe_view_backend_initialize + wpe_view_backend_dispatch_set_size
     * removed — WPEView ctor does both. Calling initialize twice creates a
     * second socketpair and leaks the first (peer-confirmed vs WPEView.cpp:317). */

    WebKitWebContext *ctx = webkit_web_context_new();
    printf("  webkit_web_context_new = %p\n", ctx);
    print_meminfo("ctx-new");

    WebKitWebViewBackend *vbackend = webkit_web_view_backend_new(wbackend, NULL, NULL);
    printf("  webkit_web_view_backend_new = %p\n", vbackend);

    WebKitWebView *view = webkit_web_view_new_with_context(vbackend, ctx);
    printf("  webkit_web_view_new_with_context = %p\n", view);
    g_view = view;
    print_meminfo("view-new");

    /* Opt the view into EME + MSE. The ENABLE_ENCRYPTED_MEDIA build flag
     * makes the code paths AVAILABLE; this setting lets a page CALL them. */
    if (webkit_web_view_get_settings
        && webkit_settings_set_enable_encrypted_media
        && webkit_settings_set_enable_mediasource) {
        WebKitSettings *settings = webkit_web_view_get_settings(view);
        webkit_settings_set_enable_encrypted_media(settings, 1);
        webkit_settings_set_enable_mediasource(settings, 1);
        if (webkit_settings_set_enable_write_console_messages_to_stdout)
            webkit_settings_set_enable_write_console_messages_to_stdout(settings, 1);
        printf("  enabled EME + MSE + console-to-stdout on WebKitSettings=%p\n", settings);
    }

    if (g_signal_connect_data) {
        g_signal_connect_data(view, "load-changed",
            (GCallback)on_load_changed, NULL, NULL, 0);
        g_signal_connect_data(view, "load-failed",
            (GCallback)on_load_failed, NULL, NULL, 0);
        g_signal_connect_data(view, "web-process-terminated",
            (GCallback)on_web_process_terminated, NULL, NULL, 0);
        g_signal_connect_data(view, "notify::title",
            (GCallback)on_title_changed, NULL, NULL, 0);
        g_signal_connect_data(view, "permission-request",
            (GCallback)on_permission_request, NULL, NULL, 0);
        printf("  [signals] load-changed/load-failed/web-process-terminated/notify::title/permission-request connected\n");
    }

    webkit_web_view_load_uri(view, test_url);
    printf("  load_uri(%s)\n", test_url);

    if (wpe_view_backend_dispatch_frame_displayed) {
        wpe_view_backend_dispatch_frame_displayed(wbackend);
        printf("  initial wpe_view_backend_dispatch_frame_displayed\n");
    }

    /* allow TIMEOUT_MS env override, default 20s */
    unsigned timeout_ms = 20000;
    const char *env_t = getenv("TITAN_RENDER_TIMEOUT_MS");
    if (env_t && atoi(env_t) > 0) timeout_ms = atoi(env_t);
    g_loop = g_main_loop_new(NULL, 0);
    g_timeout_add(timeout_ms, bail_on_timeout, g_loop);
    printf("\n[loop] run %u ms...\n", timeout_ms);
    g_main_loop_run(g_loop);
    g_main_loop_unref(g_loop);

    print_meminfo("end");
    printf("\n[done] total frames (EGL/wl/dmabuf/shm combined): %d\n", g_frame_count);
    return 0;
}

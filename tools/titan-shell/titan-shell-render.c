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
 *
 * TITAN_RENDER_DIRECT=1: no fdo and no window here. libWPEBackend-titan.so
 * (TITAN_RENDER_BACKEND) makes the web process draw straight to the stock
 * Weston through libmali's own window, the way the stock browser does; this
 * process hosts the view and counts the frames the web process commits.
 */

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>
#include <dlfcn.h>
#include <sched.h>
#include <sys/mount.h>
#include <errno.h>
#include <stdbool.h>

#include "present.h"
#include "namkeys.h"
#include "titan-keymap.h"
#include "namapps.h"
#include "settings.h"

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
static unsigned    (*g_unix_fd_add)(int fd, int condition, int (*)(int, int, void*), void*) = NULL;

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
/* libwpe 1.14 include/wpe/input.h, struct wpe_input_keyboard_event (checked against the header). */
struct titan_wpe_keyboard_event { uint32_t time; uint32_t key_code; uint32_t hardware_key_code; bool pressed; uint32_t modifiers; };
static void        (*wpe_view_backend_dispatch_keyboard_event)(wpe_view_backend*, struct titan_wpe_keyboard_event*) = NULL;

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

/* TITAN_RENDER_DIRECT=1 */
static wpe_view_backend*     (*wpe_view_backend_titan_create)(uint32_t, uint32_t) = NULL;
static unsigned              (*webkit_web_view_add_frame_displayed_callback)(WebKitWebView*,
    void (*)(WebKitWebView*, void*), void*, void (*)(void*)) = NULL;

/* WebKitSettings — need these to enable EME at runtime even when the build has
 * ENABLE_ENCRYPTED_MEDIA=ON + ENABLE_THUNDER=ON (the compile flag only makes
 * the code path AVAILABLE; a page's view must still opt in). */
typedef void WebKitSettings;
static WebKitSettings*       (*webkit_web_view_get_settings)(WebKitWebView*) = NULL;
static void                  (*webkit_settings_set_enable_encrypted_media)(WebKitSettings*, int) = NULL;
static void                  (*webkit_settings_set_enable_mediasource)(WebKitSettings*, int) = NULL;
static void                  (*webkit_settings_set_enable_write_console_messages_to_stdout)(WebKitSettings*, int) = NULL;
static void                  (*webkit_settings_set_allow_file_access_from_file_urls)(WebKitSettings*, int) = NULL;
static void                  (*webkit_settings_set_allow_universal_access_from_file_urls)(WebKitSettings*, int) = NULL;
static void                  (*webkit_web_view_set_background_color)(WebKitWebView*, void*) = NULL;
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
static const char *g_home_url = NULL;   /* the page given on the command line */
static int g_nam_foreground = 0;        /* appmgr has told us we are the foreground app */
/* TITAN_RENDER_PRESENT=1: draw the exported frames into a window on the
 * panel (present.c) instead of only counting them. */
static int g_present = 0;
static wpe_fdo_egl_exported_image *g_pending_image = NULL; /* the image the compositor is showing */
static wpe_fdo_egl_exported_image *g_queued_image = NULL;  /* exported while a commit was outstanding */
static int g_commit_outstanding = 0;   /* committed, compositor has not reported it shown yet */
static unsigned g_presented_count = 0; /* frame callbacks received from the compositor */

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

static int g_phi_host;
static void phi_host_push_state(void);

/* The page that is showing is the home page. Not the same as asking for the view's address: that is
 * already the next page's while a page is still loading. */
static int g_home_committed;
static int page_is_home_origin(void);
static void set_page_width(int width);
static void on_load_changed(WebKitWebView *v, int event, void *data) {
    (void)v; (void)data;
    printf("  [load-changed] event=%d (%s)  frames=%d\n", event, load_event_name(event), g_frame_count);
    /* The address is asked for when a load starts or is redirected. At COMMITTED it can already be
     * that of the next page, if Home was pressed in between. */
    static int coming_home;
    if (event == 0 /* STARTED */ || event == 1 /* REDIRECTED */) coming_home = page_is_home_origin();
    if (event == 2 /* COMMITTED */) {
        g_home_committed = coming_home;
        if (g_home_committed) set_page_width(1920);
    }
    if (g_phi_host && (event == 2 /* COMMITTED */ || event == 3 /* FINISHED */))
        phi_host_push_state();
    /* M3.3 debugging aid, off unless asked for: it hides the view for three
     * seconds out of every six, which also pauses muted autoplay video. */
    const char *tick = getenv("TITAN_RENDER_VIS_TICK");
    if (event == 3 /* FINISHED */ && g_timeout_add && g_wbackend && tick && atoi(tick)) {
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

static unsigned g_web_deaths;
static void on_web_process_terminated(WebKitWebView *v, int reason, void *data) {
    (void)v; (void)data;
    printf("  [web-process-terminated] reason=%d\n", reason);
    /* One dead page (a heavy web app, say): back to the home page. A second within a minute: give
     * up without the "[done]" line, so that the slot script counts a failed start. */
    g_web_deaths++;
    static time_t last;
    time_t now = time(NULL);
    if (!g_home_url || !webkit_web_view_load_uri || (last && now - last < 60)) {
        printf("  [shell] the web process keeps ending, giving up\n");
        fflush(stdout);
        _exit(3);
    }
    last = now;
    webkit_web_view_load_uri(v, g_home_url);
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

/* Presentation is over (compositor gone, or a frame could not be committed): go back
 * to completing frames without showing them, so the page keeps running. */
static void stop_presenting(const char *why) {
    if (!g_present) return;
    g_present = 0;
    fprintf(stderr, "  [present] stopped: %s\n", why);
    wpe_fdo_egl_exported_image *held[2] = { g_pending_image, g_queued_image };
    int owed_frame_complete = g_queued_image != NULL;
    g_pending_image = g_queued_image = NULL;
    g_commit_outstanding = 0;
    for (int i = 0; i < 2; i++)
        if (held[i] && g_exportable && wpe_view_backend_exportable_fdo_egl_dispatch_release_exported_image)
            wpe_view_backend_exportable_fdo_egl_dispatch_release_exported_image(g_exportable, held[i]);
    /* A queued frame had not been completed yet; WPE is waiting for that. */
    if (owed_frame_complete && g_exportable && wpe_view_backend_exportable_fdo_dispatch_frame_complete)
        wpe_view_backend_exportable_fdo_dispatch_frame_complete(g_exportable);
}

/* Hands one image to the compositor and lets WPE start on its next frame.  The image
 * stays ours until the next commit replaces it, so the GPU never samples a buffer WPE
 * is drawing into. */
static void commit_image(wpe_fdo_egl_exported_image *image) {
    wpe_fdo_egl_exported_image *previous = g_pending_image;
    g_pending_image = image;
    g_commit_outstanding = 1;
    int presented = present_image(wpe_fdo_egl_exported_image_get_egl_image(image));
    if (wpe_view_backend_exportable_fdo_dispatch_frame_complete)
        wpe_view_backend_exportable_fdo_dispatch_frame_complete(g_exportable);
    if (previous && wpe_view_backend_exportable_fdo_egl_dispatch_release_exported_image)
        wpe_view_backend_exportable_fdo_egl_dispatch_release_exported_image(g_exportable, previous);
    if (presented != 0) stop_presenting("the frame could not be handed to the compositor");
}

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
    if (g_present) {
        /* Pipelined and paced by the panel: a frame is committed as soon as it arrives
         * (WPE starts on the next one straight away) unless the previous commit has
         * not been shown yet; then it waits, and with it WPE's frame-complete, until
         * the compositor reports that frame (on_frame_presented).  WPE therefore never
         * runs ahead of the panel by more than one frame, and stops when the window
         * is not being shown.  The compositor's report may already be in the socket. */
        if (g_commit_outstanding && present_dispatch() != 0) {
            stop_presenting("the compositor connection closed");
        } else if (g_commit_outstanding) {
            /* Normally at most one, since WPE waits for frame-complete; a second one can
             * arrive across a web-process swap, and the superseded image must go back. */
            if (g_queued_image && wpe_view_backend_exportable_fdo_egl_dispatch_release_exported_image)
                wpe_view_backend_exportable_fdo_egl_dispatch_release_exported_image(g_exportable, g_queued_image);
            g_queued_image = image;
            return;
        } else {
            commit_image(image);
            return;
        }
    }
    if (g_exportable && wpe_view_backend_exportable_fdo_dispatch_frame_complete)
        wpe_view_backend_exportable_fdo_dispatch_frame_complete(g_exportable);
    if (g_exportable && wpe_view_backend_exportable_fdo_egl_dispatch_release_exported_image)
        wpe_view_backend_exportable_fdo_egl_dispatch_release_exported_image(g_exportable, image);
}

static void on_frame_presented(void) {
    g_presented_count++;
    g_commit_outstanding = 0;
    if (g_present && g_queued_image) {
        wpe_fdo_egl_exported_image *image = g_queued_image;
        g_queued_image = NULL;
        commit_image(image);
    }
}

/* GLib reports a hung-up descriptor as ready for ever, so a dead compositor
 * connection has to end both sources, not just be logged. */
static int on_compositor_readable(int fd, int condition, void *data) {
    (void)fd; (void)data;
    if (!g_present) return 0;
    if ((condition & (0x8 | 0x10)) /* G_IO_ERR | G_IO_HUP */ || present_dispatch() != 0) {
        stop_presenting("the compositor connection closed");
        return 0;
    }
    return 1;
}
static int on_compositor_tick(void *data) {
    (void)data;
    if (!g_present) return 0;
    if (present_dispatch() != 0) {
        stop_presenting("the compositor connection closed");
        return 0;
    }
    return 1;
}

/* "WIDTHxHEIGHT" from the environment, or the given default. */
static void size_from_env(const char *name, int *width, int *height) {
    const char *value = getenv(name);
    if (!value) return;
    char *end = NULL;
    long w = strtol(value, &end, 10);
    if (end == value || *end != 'x') return;
    const char *second = end + 1;
    long h = strtol(second, &end, 10);
    if (end == second || *end != '\0') return;
    if (w < 16 || w > 4096 || h < 16 || h > 4096) return;
    *width = (int)w;
    *height = (int)h;
}

/* TITAN_RENDER_DIRECT=1: the backend reports each frame the web process
 * committed to Weston. */
static void on_frame_displayed(WebKitWebView *v, void *data) {
    (void)v; (void)data;
    if (++g_frame_count == 1)
        printf("  [FRAME 1] direct: committed to Weston by the web process\n");
}

/* TITAN_RENDER_NAM_APP=<nvt.app.ini name>: the remote through appmgr (input/namkeys.c).
 * Keys go to the page as WPE keyboard events; EXIT gives the foreground back;
 * BACKGROUND or KILL from appmgr ends the run, so libmali's window goes away. */
static void run_in_page(const char *script);
static int on_nam_readable(int fd, int condition, void *data) {
    (void)fd; (void)data;
    struct namkeys_event ev;
    while (namkeys_read(&ev)) {
        if (ev.type == NAMKEYS_KEY) {
            struct titan_key key = { 0, 0, "?" };
            titan_keymap_lookup(ev.key_symbol, &key);
            printf("  [remote] %s %s (sym %#x) -> keysym %#x\n", key.name,
                   ev.pressed ? "down" : "up", ev.key_symbol, key.keysym);
            if (ev.pressed && ev.key_symbol == 0xF062 /* EXIT */) {
                namkeys_request_state(NAMKEYS_STATE_BACKGROUND);
                continue;
            }
            if (g_phi_host && key.keysym == 0x1008ff26 /* WPE_KEY_Back */) {
                /* The TV's UI page expects Back as keyCode 8 (VK_BACK), as the stock browser sends it. */
                key.keysym = 0xff08;            /* WPE_KEY_BackSpace */
                key.hardware_key_code = 14 + 8; /* KEY_BACKSPACE, XKB */
            }
            if (key.keysym && g_wbackend && wpe_view_backend_dispatch_keyboard_event) {
                struct titan_wpe_keyboard_event k = { ev.time_ms, key.keysym, key.hardware_key_code, ev.pressed, 0 };
                wpe_view_backend_dispatch_keyboard_event(g_wbackend, &k);
            }
        } else if (ev.type == NAMKEYS_STATE) {
            printf("  [appmgr] state %u\n", ev.state);
            if (ev.state == NAMKEYS_STATE_FOREGROUND && g_wbackend) {
                wpe_view_backend_add_activity_state(g_wbackend,
                    WPE_VIEW_ACTIVITY_STATE_VISIBLE | WPE_VIEW_ACTIVITY_STATE_FOCUSED);
                /* appmgr re-sends FOREGROUND when the user presses Home while we are already
                 * in front (the Home hook switches our slot on again): go to the home page. */
                if (g_nam_foreground && g_view && g_home_url) {
                    const char *now = webkit_web_view_get_uri ? webkit_web_view_get_uri(g_view) : NULL;
                    if (!now || strcmp(now, g_home_url) != 0) {
                        printf("  [appmgr] Home while in front: loading %s\n", g_home_url);
                        webkit_web_view_load_uri(g_view, g_home_url);
                    } else {
                        printf("  [appmgr] Home while in front: already on the home page\n");
                        run_in_page("window.titanShell&&titanShell.onHome&&titanShell.onHome()");
                    }
                }
                g_nam_foreground = 1;
            }
            else if ((ev.state == NAMKEYS_STATE_BACKGROUND || ev.state == NAMKEYS_STATE_KILL) && g_loop)
                g_main_loop_quit(g_loop);
        } else {
            printf("  [appmgr] command %#x\n", ev.command);
        }
    }
    return (condition & (0x8 | 0x10)) ? 0 : 1; /* G_IO_ERR | G_IO_HUP */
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

/* ---- page -> shell messages -------------------------------------------------
 * The home page talks to the shell with
 *     window.webkit.messageHandlers.titan.postMessage("apps?")
 *     window.webkit.messageHandlers.titan.postMessage("launch:<app>")
 * where <app> is an nvt.app.ini name from TITAN_RENDER_APPS. The shell answers by calling
 * window.titanShell.onApps({name: state, ...}) or .onLaunch(name, resultCode) in the page.
 * Only pages from the home page's own origin are listened to. */
static char g_apps[256];                 /* ",netflix,youtube," from TITAN_RENDER_APPS */
static void *(*webkit_javascript_result_get_js_value_p)(void*) = NULL;
static int   (*jsc_value_is_string_p)(void*) = NULL;
static char *(*jsc_value_to_string_p)(void*) = NULL;
static void  (*webkit_web_view_run_javascript_p)(WebKitWebView*, const char*, void*, void*, void*) = NULL;
static void  (*g_free_p)(void*) = NULL;

/* TITAN_RENDER_PHI_HOST=1: host the TV's PHI UI page. Off by default; all
 * existing TITAN_RENDER_* behaviour is unchanged when it is off.
 * Env: TITAN_RENDER_PHI_SHIM (default /swdl/telnet/phi-host-shim.js),
 *      TITAN_RENDER_PHI_SHOW=0|1 (default 1), TITAN_RENDER_PHI_FOCUS=0|1 (default 1),
 *      TITAN_RENDER_PHI_MAIN_URL and TITAN_RENDER_PHI_CURRENT_URL
 *      (defaults: onlinelauncher). */
static int g_phi_host = 0;
static int g_phi_show = 1;
static int g_phi_focus = 1;
static char g_phi_main_url[512] = "onlinelauncher";
static char g_phi_current_url[512] = "onlinelauncher";
static void *(*webkit_user_content_manager_new)(void) = NULL;
static void *(*webkit_user_script_new)(const char*, int, int, const char* const*, const char* const*) = NULL;
static void  (*webkit_user_content_manager_add_script)(void*, void*) = NULL;
static int   (*webkit_user_content_manager_register_script_message_handler)(void*, const char*) = NULL;

/* Length of "scheme://host[:port]" in url, 0 if it has none. */
static size_t origin_length(const char *url) {
    const char *p = url ? strstr(url, "://") : NULL;
    if (!p) return 0;
    p += 3;
    while (*p && *p != '/' && *p != '?' && *p != '#') p++;
    return (size_t)(p - url);
}

static int page_is_home_origin(void) {
    const char *now = (g_view && webkit_web_view_get_uri) ? webkit_web_view_get_uri(g_view) : NULL;
    if (!now || !g_home_url) return 0;
    if (!strncmp(g_home_url, "file:", 5)) { /* no host to compare: only the home page itself */
        size_t len = strcspn(g_home_url, "?#");
        return strcspn(now, "?#") == len && strncmp(now, g_home_url, len) == 0;
    }
    size_t n = origin_length(g_home_url);
    return n && origin_length(now) == n && strncmp(now, g_home_url, n) == 0;
}

/* Pages built for a 1280x720 screen are shown enlarged; everything else at its own size. */
static void (*webkit_web_view_set_zoom_level_p)(WebKitWebView*, double) = NULL;
static void set_page_width(int width) {
    if (g_view && webkit_web_view_set_zoom_level_p)
        webkit_web_view_set_zoom_level_p(g_view, width == 1280 ? 1.5 : 1.0);
}

/* Marker for the Home hook in the TV's UI page (titan-home.js): an app was started from the shell,
 * so when the TV's UI comes back to the front after it, the hook brings the shell back. Written
 * just before the switch-on, deleted when the shell starts and when the switch-on fails. */
#define LAUNCHED_APP_MARKER "/tmp/titan-shell.launched-app"

static int app_is_allowed(const char *app) {
    char needle[48];
    size_t n = strlen(app);
    if (!n || n > 40) return 0;
    for (size_t i = 0; i < n; i++)
        if (!((app[i] >= 'a' && app[i] <= 'z') || (app[i] >= '0' && app[i] <= '9') || app[i] == '_' || app[i] == '.'))
            return 0;
    snprintf(needle, sizeof needle, ",%s,", app);
    return strstr(g_apps, needle) != NULL;
}

static void run_in_page(const char *script) {
    if (g_view && webkit_web_view_run_javascript_p)
        webkit_web_view_run_javascript_p(g_view, script, NULL, NULL, NULL);
}

/* An app that never came to the front: without this the old marker would hide the next start. */
static unsigned g_launch_count;
static int launch_timed_out(void *data) {
    if ((unsigned)(size_t)data == g_launch_count && unlink(LAUNCHED_APP_MARKER) == 0)
        printf("  [shell] still in front 30 s after starting an app: marker removed\n");
    return 0;
}

/* The home page has drawn and is still alive: this start worked (see the slot script). */
static int home_is_ok(void *data) {
    const char *file = getenv("TITAN_RENDER_OK_FILE");
    if ((unsigned)(size_t)data != g_web_deaths) return 0; /* it has died since */
    if (file && *file && g_frame_count > 0 && unlink(file) == 0)
        printf("  [shell] the home page works: failed-start count cleared\n");
    return 0;
}

/* TV settings (settings.c). The answer comes on another thread and is handed to the page on this one. */
static int settings_to_page(void *text) {
    if (g_home_committed) run_in_page(text);
    free(text);
    return 0;
}
static void on_settings_answer(unsigned id, const char *status, const char *values) {
    char *script = NULL;
    if (asprintf(&script, "window.titanShell&&titanShell.onSettings&&titanShell.onSettings(%u,\"%s\",\"%s\")", id, status, values) > 0 && g_timeout_add)
        g_timeout_add(0, settings_to_page, script);
}

static void on_script_message(void *manager, void *js_result, void *data) {
    (void)manager; (void)data;
    if (!webkit_javascript_result_get_js_value_p || !jsc_value_is_string_p || !jsc_value_to_string_p) return;
    void *value = webkit_javascript_result_get_js_value_p(js_result);
    if (!value || !jsc_value_is_string_p(value)) return;
    char *message = jsc_value_to_string_p(value);
    if (!message) return;
    char script[1024];
    if (!g_home_committed) {
        printf("  [shell] message from a page outside the home origin ignored\n");
    } else if (!strcmp(message, "apps?")) {
        size_t used = (size_t)snprintf(script, sizeof script, "window.titanShell&&titanShell.onApps&&titanShell.onApps({");
        const char *p = g_apps + 1;
        int first = 1;
        while (*p && used < sizeof script - 80) {
            const char *end = strchr(p, ',');
            if (!end) break;
            char app[48];
            snprintf(app, sizeof app, "%.*s", (int)(end - p), p);
            uint32_t pid = 0, state = NAMAPPS_STATE_UNKNOWN;
            if (*app && namapps_probe(app, &pid, &state) != 0) state = NAMAPPS_STATE_UNKNOWN;
            if (*app) used += (size_t)snprintf(script + used, sizeof script - used, "%s\"%s\":%u", first ? "" : ",", app, state);
            first = 0;
            p = end + 1;
        }
        snprintf(script + used, sizeof script - used, "})");
        run_in_page(script);
    } else if (!strncmp(message, "launch:", 7)) {
        const char *app = message + 7;
        int rc = -1;
        if (app_is_allowed(app)) {
            FILE *marker = fopen(LAUNCHED_APP_MARKER, "w");
            if (marker) { fprintf(marker, "%s\n", app); fclose(marker); }
            else printf("  [shell] cannot write %s: %s\n", LAUNCHED_APP_MARKER, strerror(errno));
            rc = namapps_switch_on(app, "");
            g_launch_count++;
            if (rc != 0) unlink(LAUNCHED_APP_MARKER);
            else if (g_timeout_add) g_timeout_add(30000, launch_timed_out, (void*)(size_t)g_launch_count);
            printf("  [shell] switch on %s -> %d\n", app, rc);
            snprintf(script, sizeof script, "window.titanShell&&titanShell.onLaunch&&titanShell.onLaunch(\"%s\",%d)", app, rc);
            run_in_page(script);
        } else {
            printf("  [shell] launch request for an app that is not in TITAN_RENDER_APPS ignored\n");
        }
    } else if (!strncmp(message, "set:", 4)) { /* "set:<name>:<value>", or "set:get:0" to read them all */
        char name[32];
        int value, end = 0, id = 0;
        if (sscanf(message + 4, "%31[a-z_]:%d%n", name, &value, &end) == 2 && !message[4 + end]) id = settings_send(name, value);
        snprintf(script, sizeof script, "window.titanShell&&titanShell.onSent&&titanShell.onSent(%d)", id);
        run_in_page(script);
    } else if (!strcmp(message, "ready")) {
        if (g_timeout_add) g_timeout_add(5000, home_is_ok, (void*)(size_t)g_web_deaths);
    } else if (!strncmp(message, "open:720p:http", 14) || !strncmp(message, "open:1080p:http", 15)) {
        const char *url = strchr(message + 5, ':') + 1;
        if (!strncmp(url, "https://", 8) || !strncmp(url, "http://", 7)) {
            printf("  [shell] opening a web app (%.*s)\n", (int)origin_length(url), url);
            set_page_width(message[5] == '7' ? 1280 : 1920);
            webkit_web_view_load_uri(g_view, url);
        }
    } else {
        printf("  [shell] unknown message ignored\n");
    }
    if (g_free_p) g_free_p(message);
}


/* ---- PHI host mode ---------------------------------------------------------
 * The shim (phi-host-shim.js, injected at document start) talks through
 * window.webkit.messageHandlers.phiHost. Native->page uses
 * window.__phiHostDeliver(jsonString) and window.__phiHostSetState(obj). */
static char *read_text_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long n = ftell(f);
    if (n < 0 || n > (1 << 20)) { fclose(f); return NULL; }
    rewind(f);
    char *buf = (char*)malloc((size_t)n + 1);
    if (!buf) { fclose(f); return NULL; }
    size_t got = fread(buf, 1, (size_t)n, f);
    fclose(f);
    buf[got] = '\0';
    return buf;
}

/* Extract a JSON string value for key (no external JSON library). */
static int json_get_string(const char *json, const char *key, char *out, size_t outcap) {
    if (!json || !key || !out || outcap == 0) return 0;
    char pat[96];
    snprintf(pat, sizeof pat, "\"%s\"", key);
    const char *p = json;
    while ((p = strstr(p, pat)) != NULL) {
        const char *q = p + strlen(pat);
        while (*q == ' ' || *q == '\t' || *q == '\n' || *q == '\r') q++;
        if (*q == ':') { p = q + 1; break; }
        p += strlen(pat);
    }
    if (!p) return 0;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p != '"') return 0;
    p++;
    size_t j = 0;
    while (*p && *p != '"' && j + 1 < outcap) {
        if (*p == '\\') {
            p++;
            switch (*p) {
                case '"': out[j++] = '"'; break;
                case '\\': out[j++] = '\\'; break;
                case '/': out[j++] = '/'; break;
                case 'b': out[j++] = '\b'; break;
                case 'f': out[j++] = '\f'; break;
                case 'n': out[j++] = '\n'; break;
                case 'r': out[j++] = '\r'; break;
                case 't': out[j++] = '\t'; break;
                case 'u': {
                    unsigned v = 0;
                    for (int k = 1; k <= 4; k++) {
                        char c = p[k];
                        v <<= 4;
                        if (c >= '0' && c <= '9') v |= (unsigned)(c - '0');
                        else if (c >= 'a' && c <= 'f') v |= (unsigned)(c - 'a' + 10);
                        else if (c >= 'A' && c <= 'F') v |= (unsigned)(c - 'A' + 10);
                    }
                    if (v < 0x80) out[j++] = (char)v;
                    else if (v < 0x800) {
                        if (j + 2 < outcap) { out[j++] = (char)(0xc0 | (v >> 6)); out[j++] = (char)(0x80 | (v & 0x3f)); }
                    } else {
                        if (j + 3 < outcap) { out[j++] = (char)(0xe0 | (v >> 12)); out[j++] = (char)(0x80 | ((v >> 6) & 0x3f)); out[j++] = (char)(0x80 | (v & 0x3f)); }
                    }
                    p += 4;
                    break;
                }
                default: if (*p) out[j++] = *p; break;
            }
            if (*p) p++;
        } else {
            out[j++] = *p++;
        }
    }
    out[j] = '\0';
    return *p == '"';
}

static void js_append_quoted(char *dst, size_t cap, size_t *used, const char *s) {
    if (*used + 1 < cap) dst[(*used)++] = '"';
    for (const unsigned char *p = (const unsigned char*)(s ? s : ""); *p; p++) {
        char tmp[8];
        const char *add = NULL;
        if (*p == '"') add = "\\\"";
        else if (*p == '\\') add = "\\\\";
        else if (*p == '\n') add = "\\n";
        else if (*p == '\r') add = "\\r";
        else if (*p == '\t') add = "\\t";
        else if (*p < 0x20) { snprintf(tmp, sizeof tmp, "\\u%04x", *p); add = tmp; }
        else { tmp[0] = (char)*p; tmp[1] = '\0'; add = tmp; }
        size_t n = strlen(add);
        if (*used + n + 1 < cap) { memcpy(dst + *used, add, n); *used += n; }
    }
    if (*used + 1 < cap) dst[(*used)++] = '"';
    dst[*used] = '\0';
}

static void phi_host_push_state(void) {
    if (!g_phi_host || !g_view) return;
    /* TITAN_RENDER_KEYLOG=1: log every key the page receives (test aid; listens only). */
    const char *keylog = getenv("TITAN_RENDER_KEYLOG");
    if (keylog && atoi(keylog))
        run_in_page("if(!window.__titanKeyLog){window.__titanKeyLog=1;['keydown','keyup'].forEach(function(t){"
                    "addEventListener(t,function(e){var a=document.activeElement;console.log('[KEYLOG] '+t+' '+e.key+' '+e.keyCode+"
                    "' focus='+(a?(a.id||a.className||a.tagName):'none'))},true)})}");
    char script[2048];
    size_t u = 0;
    u += (size_t)snprintf(script + u, sizeof script - u,
        "window.__phiHostSetState&&window.__phiHostSetState({webuiShowHide:%s,\"mainWindowUrl\":",
        g_phi_show ? "true" : "false");
    js_append_quoted(script, sizeof script, &u, g_phi_main_url);
    u += (size_t)snprintf(script + u, sizeof script - u, ",\"currentUrl\":");
    js_append_quoted(script, sizeof script, &u, g_phi_current_url);
    snprintf(script + u, sizeof script - u, "})");
    run_in_page(script);
}

static void phi_host_apply_activity(void) {
    if (!g_phi_host || !g_wbackend) return;
    if (g_phi_focus) wpe_view_backend_add_activity_state(g_wbackend, WPE_VIEW_ACTIVITY_STATE_FOCUSED);
    else if (wpe_view_backend_remove_activity_state)
        wpe_view_backend_remove_activity_state(g_wbackend, WPE_VIEW_ACTIVITY_STATE_FOCUSED);
}

static void phi_host_set_state(int show, int focus, const char *why) {
    g_phi_show = show ? 1 : 0;
    g_phi_focus = focus ? 1 : 0;
    printf("  [phi] state show=%d focus=%d (%s)\n", g_phi_show, g_phi_focus, why);
    phi_host_apply_activity();
    phi_host_push_state();
}

static void on_phi_host_message(void *manager, void *js_result, void *data) {
    (void)manager; (void)data;
    if (!webkit_javascript_result_get_js_value_p || !jsc_value_is_string_p || !jsc_value_to_string_p) return;
    void *value = webkit_javascript_result_get_js_value_p(js_result);
    if (!value || !jsc_value_is_string_p(value)) return;
    char *outer = jsc_value_to_string_p(value);
    if (!outer) return;
    char kind[64] = "", inner[4096] = "";
    json_get_string(outer, "kind", kind, sizeof kind);
    if (!strcmp(kind, "platformMessage")) {
        if (json_get_string(outer, "message", inner, sizeof inner)) {
            char cmd[128] = "", status[64] = "";
            json_get_string(inner, "cmd", cmd, sizeof cmd);
            json_get_string(inner, "status", status, sizeof status);
            printf("  [phi] platform %s%s%s\n", cmd[0] ? cmd : "(no cmd)",
                   status[0] ? " status=" : "", status);
            if (!strcmp(cmd, "setFocus")) {
                phi_host_set_state(1, 1, "setFocus");
            } else if (!strcmp(cmd, "webuiInfoNotify")) {
                if (!strcmp(status, "hide")) phi_host_set_state(0, 0, "webuiInfoNotify hide");
                else if (!strcmp(status, "showFocus")) phi_host_set_state(1, 1, "webuiInfoNotify showFocus");
                else if (!strcmp(status, "showUnfocus")) phi_host_set_state(1, 0, "webuiInfoNotify showUnfocus");
            } else if (!strcmp(cmd, "displayNonFocusUi")) {
                if (!strcmp(status, "true")) phi_host_set_state(1, 0, "displayNonFocusUi true");
                else if (!strcmp(status, "false")) phi_host_set_state(0, 0, "displayNonFocusUi false");
            } else if (!strcmp(cmd, "getMemoryInfo") || !strcmp(cmd, "getNetSpeetTest")) {
                printf("  [phi] query %s (no reply implemented yet)\n", cmd);
            }
        } else {
            printf("  [phi] platform message without message field\n");
        }
    } else if (!strcmp(kind, "Jsplugin_set_mouse_show_hide")) {
        char val[32] = "";
        json_get_string(outer, "value", val, sizeof val);
        printf("  [phi] mouse_show_hide=%s\n", val);
    } else if (!strcmp(kind, "Sunrise.onAction")) {
        char action[64] = "", sval[256] = "";
        json_get_string(outer, "action", action, sizeof action);
        json_get_string(outer, "value", sval, sizeof sval);
        printf("  [phi] Sunrise.onAction(%s, %s)\n", action, sval);
    } else {
        printf("  [phi] message kind=%s\n", kind[0] ? kind : "?");
    }
    if (g_free_p) g_free_p(outer);
}

static int bail_on_timeout(void *data) {
    printf("  [loop] timeout, frames seen = %d, compositor frame callbacks = %u, quit\n", g_frame_count, g_presented_count);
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

    const char *phi_env = getenv("TITAN_RENDER_PHI_HOST");
    g_phi_host = phi_env && *phi_env && atoi(phi_env) != 0;
    if (g_phi_host) {
        const char *e = getenv("TITAN_RENDER_PHI_SHOW");
        if (e && *e) g_phi_show = atoi(e) != 0;
        e = getenv("TITAN_RENDER_PHI_FOCUS");
        if (e && *e) g_phi_focus = atoi(e) != 0;
        e = getenv("TITAN_RENDER_PHI_MAIN_URL");
        if (e && *e) snprintf(g_phi_main_url, sizeof g_phi_main_url, "%s", e);
        e = getenv("TITAN_RENDER_PHI_CURRENT_URL");
        if (e && *e) snprintf(g_phi_current_url, sizeof g_phi_current_url, "%s", e);
        else snprintf(g_phi_current_url, sizeof g_phi_current_url, "%s", g_phi_main_url);
        printf("  [phi] host mode on (initial show=%d focus=%d main=%s current=%s)\n",
               g_phi_show, g_phi_focus, g_phi_main_url, g_phi_current_url);
    }

    /* TITAN_RENDER_RUNTIME: the runtime tree (usr/lib, usr/libexec, usr/share) to run on. */
    const char *runtime = getenv("TITAN_RENDER_RUNTIME");
    if (!runtime || !*runtime) runtime = "/mtd_rwarea/apdat/titan-shell";
    char rt_libexec[512], rt_lib[512], rt_share[512];
    snprintf(rt_libexec, sizeof rt_libexec, "%s/usr/libexec", runtime);
    snprintf(rt_lib, sizeof rt_lib, "%s/usr/lib", runtime);
    snprintf(rt_share, sizeof rt_share, "%s/usr/share", runtime);
    printf("[runtime] %s\n", runtime);

    if (unshare(CLONE_NEWNS) != 0) {
        fprintf(stderr, "unshare failed: %s\n", strerror(errno));
    } else {
        mount(NULL, "/", NULL, MS_SLAVE | MS_REC, NULL);
        if (mount(rt_libexec, "/usr/libexec",
                  NULL, MS_BIND, NULL) != 0)
            fprintf(stderr, "bind libexec failed: %s\n", strerror(errno));
        /* Also overlay /usr/lib so child WPEWebProcess finds injected-bundle + share/ */
        if (mount("tmpfs", "/tmp/wpe-usrlib-src", "tmpfs", 0, NULL) == 0) {}
        /* simpler: bind-mount the whole tarball /usr/lib over /usr/lib. The child
         * process inherits this mount ns; our LD_LIBRARY_PATH still points to it. */
        if (mount(rt_lib, "/usr/lib",
                  NULL, MS_BIND, NULL) != 0)
            fprintf(stderr, "bind /usr/lib failed: %s\n", strerror(errno));
        if (mount(rt_share, "/usr/share",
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
    /* 1.1 is WPE WebKit with libsoup3 (2.54 runtime), 1.0 the libsoup2 one (2.42 runtime). */
    const char *wk_name = "libWPEWebKit-1.1.so.0";
    char wk_path[600];
    snprintf(wk_path, sizeof wk_path, "%s/%s", rt_lib, wk_name);
    if (access(wk_path, R_OK) != 0) wk_name = "libWPEWebKit-1.0.so.3";
    void *libwk  = dlopen(wk_name, RTLD_NOW | RTLD_GLOBAL);
    printf("  engine: %s\n", wk_name);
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
    RESOLVE_OPT(glib, g_unix_fd_add);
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
    RESOLVE_OPT(libwpe, wpe_view_backend_dispatch_keyboard_event);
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
    RESOLVE_OPT(libwk, webkit_settings_set_allow_file_access_from_file_urls);
    RESOLVE_OPT(libwk, webkit_settings_set_allow_universal_access_from_file_urls);
    RESOLVE_OPT(libwk, webkit_web_view_set_background_color);
    RESOLVE_OPT(libwk, webkit_web_view_get_estimated_load_progress);
    RESOLVE_OPT(libwk, webkit_web_view_is_loading);
    RESOLVE_OPT(libwk, webkit_web_view_get_uri);
    RESOLVE_OPT(libwk, webkit_web_view_get_title);
    RESOLVE_OPT(libwk, webkit_web_view_add_frame_displayed_callback);
    RESOLVE_OPT(libwk, webkit_permission_request_allow);
    RESOLVE_OPT(libwk, webkit_permission_request_deny);
    RESOLVE_OPT(libwk, webkit_user_content_manager_new);
    RESOLVE_OPT(libwk, webkit_user_script_new);
    RESOLVE_OPT(libwk, webkit_user_content_manager_add_script);
    RESOLVE_OPT(libwk, webkit_user_content_manager_register_script_message_handler);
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
    const char *direct_env = getenv("TITAN_RENDER_DIRECT");
    int direct_mode = !shm_mode && direct_env && atoi(direct_env);
    const char *titan_backend = getenv("TITAN_RENDER_BACKEND");
    if (!titan_backend) titan_backend = "libWPEBackend-titan.so";
    if (direct_mode) {
        /* The web process loads the same library by this name (WebKit passes it on). */
        void *libtitan = dlopen(titan_backend, RTLD_NOW | RTLD_GLOBAL);
        if (libtitan) RESOLVE(libtitan, wpe_view_backend_titan_create);
        if (!wpe_view_backend_titan_create) {
            printf("FATAL: %s: %s\n", titan_backend,
                   libtitan ? "no wpe_view_backend_titan_create" : dlerror());
            return 2;
        }
    }
    printf("  [mode] %s\n", direct_mode ? "direct (the web process draws to Weston through libmali)"
                          : shm_mode ? "SHM (Mesa-swrast test)" : "EGL (Mali)");

    printf("\n[wayland+egl]\n");
    wl_display *disp = direct_mode ? NULL : wl_display_connect(NULL);
    printf("  wl_display_connect(NULL) = %p   (stock Weston at WAYLAND_DISPLAY)\n", disp);
    if (!disp && !shm_mode && !direct_mode) { printf("FATAL: cannot reach stock Weston\n"); return 3; }

    /* S1(c) experiment: scramble WAYLAND_DISPLAY so WPEWebProcess cannot pick up
     * stock Weston via inherited env. The child must use the socketpair fd
     * that WPEBackend-fdo hands it via WPEWebProcess argv[2].
     * Direct mode is the opposite: the child's libmali connects to stock Weston. */
    if (!direct_mode) {
        setenv("WAYLAND_DISPLAY", "nonexistent-wpe", 1);
        printf("  [env] WAYLAND_DISPLAY now = nonexistent-wpe (for child spawn)\n");
    }

    EGLDisplay egl = EGL_NO_DISPLAY;
    EGLint major = 0, minor = 0;
    if (!shm_mode && !direct_mode) {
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
        printf("  [%s] skipping eglGetDisplay/eglInitialize in parent\n", direct_mode ? "direct" : "shm");
    }
    if (!shm_mode && !direct_mode && eglQueryString) {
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

    /* The page is rendered at view size; the window on the panel is output
     * size, and present.c scales one into the other. */
    int window_w = 1920, window_h = 1080;
    size_from_env("TITAN_RENDER_WINDOW", &window_w, &window_h);
    int view_w = 1280, view_h = 720;
    const char *present_env = getenv("TITAN_RENDER_PRESENT");
    if (direct_mode || (!shm_mode && present_env && atoi(present_env))) {
        view_w = window_w;
        view_h = window_h;
    }
    size_from_env("TITAN_RENDER_SIZE", &view_w, &view_h);
    {
        /* The hole-punch video sink in the web process scales page rectangles from
         * this view size to the panel; it must see the same numbers. */
        char view_size[32];
        snprintf(view_size, sizeof view_size, "%dx%d", view_w, view_h);
        setenv("TITAN_VIDEO_VIEW_SIZE", view_size, 1);
    }

    if (direct_mode) {
        /* The web process inherits these. libmali sizes its window from
         * MALI_WAYLAND_WIDTH/HEIGHT whatever size the page is, so they follow
         * the view, and stacks it by MALI_WAYLAND_ORDER (the stock UI sits at 5). */
        int order = 7;
        const char *order_env = getenv("TITAN_RENDER_ORDER");
        if (order_env) order = atoi(order_env);
        char value[16];
        snprintf(value, sizeof value, "%d", view_w);
        setenv("MALI_WAYLAND_WIDTH", value, 1);
        snprintf(value, sizeof value, "%d", view_h);
        setenv("MALI_WAYLAND_HEIGHT", value, 1);
        snprintf(value, sizeof value, "%d", order);
        setenv("MALI_WAYLAND_ORDER", value, 1);
        setenv("MALI_EGL_PLATFORM", "wayland", 1);
        printf("\n[direct]\n  web process window %dx%d at order %d\n", view_w, view_h, order);
        if (present_env && atoi(present_env))
            printf("  [present] not used in direct mode\n");
    }

    if (!shm_mode && !direct_mode && present_env && atoi(present_env)) {
        int order = 7;  /* the stock UI sits at 5 */
        const char *order_env = getenv("TITAN_RENDER_ORDER");
        if (order_env) order = atoi(order_env);
        printf("\n[present]\n");
        if (present_init(disp, egl, window_w, window_h, order, on_frame_presented) == 0) {
            g_present = 1;
            if (g_unix_fd_add) g_unix_fd_add(present_fd(), 1 /* G_IO_IN */, on_compositor_readable, NULL);
            g_timeout_add(16, on_compositor_tick, NULL);
        } else {
            printf("  [present] unavailable; frames are only counted\n");
        }
    }

    printf("\n[wpe init]\n");
    int r = wpe_loader_init(direct_mode ? titan_backend : "libWPEBackend-fdo-1.0.so.1");
    printf("  wpe_loader_init = %d\n", r);

    wpe_view_backend *wbackend = NULL;
    if (direct_mode) {
        wbackend = wpe_view_backend_titan_create(view_w, view_h);
        printf("  wpe_view_backend_titan_create(%d, %d) = %p\n", view_w, view_h, wbackend);
    } else if (shm_mode) {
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
        g_exportable = wpe_view_backend_exportable_fdo_create(&g5, NULL, view_w, view_h);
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
        g_exportable = wpe_view_backend_exportable_fdo_egl_create(&client, NULL, view_w, view_h);
        printf("  wpe_view_backend_exportable_fdo_egl_create = %p\n", g_exportable);
    }
    if (!direct_mode) {
        if (!g_exportable) { printf("FATAL\n"); return 6; }
        wbackend = wpe_view_backend_exportable_fdo_get_view_backend(g_exportable);
        printf("  wpe_view_backend_exportable_fdo_get_view_backend = %p\n", wbackend);
    }
    if (!wbackend) { printf("FATAL: no view backend\n"); return 6; }
    g_wbackend = wbackend;

    wpe_view_backend_add_activity_state(wbackend,
        WPE_VIEW_ACTIVITY_STATE_VISIBLE | WPE_VIEW_ACTIVITY_STATE_FOCUSED
        | WPE_VIEW_ACTIVITY_STATE_IN_WINDOW);
    printf("  added activity state\n");

    /* NOTE: wpe_view_backend_initialize + wpe_view_backend_dispatch_set_size
     * removed — WPEView ctor does both. Calling initialize twice creates a
     * second socketpair and leaks the first (peer-confirmed vs WPEView.cpp:317). */

    /* Process swap on cross-site navigation. In direct mode every web process has its own
     * libmali window, and WebKit keeps the previous page's process (and so its window) alive
     * after a swap, so it is off there unless TITAN_RENDER_PSON=1. Off also means no prewarmed
     * spare web process. Needs local WebKit patch 0009 (WEBKIT_PROCESS_SWAP_ON_NAVIGATION). */
    int pson = !direct_mode;
    const char *pson_env = getenv("TITAN_RENDER_PSON");
    if (pson_env && *pson_env) pson = atoi(pson_env) != 0;
    setenv("WEBKIT_PROCESS_SWAP_ON_NAVIGATION", pson ? "1" : "0", 1);
    WebKitWebContext *ctx = webkit_web_context_new();
    printf("  webkit_web_context_new = %p  (process swap on cross-site navigation: %s)\n", ctx, pson ? "on" : "off");
    print_meminfo("ctx-new");

    WebKitWebViewBackend *vbackend = webkit_web_view_backend_new(wbackend, NULL, NULL);
    printf("  webkit_web_view_backend_new = %p\n", vbackend);

    void *phi_ucm = NULL;
    if (g_phi_host) {
        if (!webkit_user_content_manager_new || !webkit_user_script_new
            || !webkit_user_content_manager_add_script
            || !webkit_user_content_manager_register_script_message_handler
            || !g_signal_connect_data) {
            printf("FATAL: PHI host symbols missing\n");
            return 9;
        }
        const char *shim_path = getenv("TITAN_RENDER_PHI_SHIM");
        if (!shim_path || !*shim_path) shim_path = "/swdl/telnet/phi-host-shim.js";
        char *shim_src = read_text_file(shim_path);
        if (!shim_src) {
            printf("FATAL: cannot read PHI shim %s\n", shim_path);
            return 9;
        }
        phi_ucm = webkit_user_content_manager_new();
        if (!phi_ucm) {
            printf("FATAL: webkit_user_content_manager_new failed\n");
            free(shim_src);
            return 9;
        }
        g_signal_connect_data(phi_ucm, "script-message-received::phiHost",
                              (GCallback)on_phi_host_message, NULL, NULL, 0);
        if (!webkit_user_content_manager_register_script_message_handler(phi_ucm, "phiHost")) {
            printf("FATAL: could not register phiHost message handler\n");
            free(shim_src);
            return 9;
        }
        void *user_script = webkit_user_script_new(shim_src, 1 /* TOP_FRAME */,
                                                   0 /* AT_DOCUMENT_START */, NULL, NULL);
        free(shim_src);
        if (!user_script) {
            printf("FATAL: webkit_user_script_new failed\n");
            return 9;
        }
        webkit_user_content_manager_add_script(phi_ucm, user_script);
        printf("  [phi] user script %s injected at document start (ucm=%p)\n", shim_path, phi_ucm);
    }

    /* Autoplay with sound: a TV app starts playback without a key press (the stock browser
     * runs with --autoplay-policy=no-user-gesture-required). TITAN_RENDER_AUTOPLAY=0 keeps
     * WebKit's default (autoplay only without sound). */
    WebKitWebView *view = NULL;
    const char *autoplay_env = getenv("TITAN_RENDER_AUTOPLAY");
    int autoplay = !(autoplay_env && *autoplay_env && atoi(autoplay_env) == 0);
    if (autoplay) {
        void *(*object_new)(GType, const char*, ...) = (void *(*)(GType, const char*, ...))dlsym(gobj, "g_object_new");
        GType (*view_get_type)(void) = (GType (*)(void))dlsym(libwk, "webkit_web_view_get_type");
        void *(*policies_new)(const char*, ...) = (void *(*)(const char*, ...))dlsym(libwk, "webkit_website_policies_new_with_policies");
        if (object_new && view_get_type && policies_new) {
            void *policies = policies_new("autoplay", 0 /* WEBKIT_AUTOPLAY_ALLOW */, (char*)NULL);
            if (phi_ucm)
                view = object_new(view_get_type(), "backend", vbackend, "web-context", ctx,
                                  "website-policies", policies,
                                  "user-content-manager", phi_ucm, (char*)NULL);
            else
                view = object_new(view_get_type(), "backend", vbackend, "web-context", ctx,
                                  "website-policies", policies, (char*)NULL);
        } else {
            printf("  [autoplay] symbols missing, keeping WebKit's default policy\n");
            autoplay = 0;
        }
    }
    if (!view && phi_ucm) {
        void *(*object_new)(GType, const char*, ...) = (void *(*)(GType, const char*, ...))dlsym(gobj, "g_object_new");
        GType (*view_get_type)(void) = (GType (*)(void))dlsym(libwk, "webkit_web_view_get_type");
        if (object_new && view_get_type)
            view = object_new(view_get_type(), "backend", vbackend, "web-context", ctx,
                              "user-content-manager", phi_ucm, (char*)NULL);
    }
    if (!view) view = webkit_web_view_new_with_context(vbackend, ctx);
    printf("  [autoplay] %s\n", autoplay ? "allowed with sound" : "WebKit default (without sound only)");
    printf("  webkit_web_view_new_with_context = %p\n", view);
    g_view = view;
    if (g_phi_host) phi_host_apply_activity();
    print_meminfo("view-new");
    if (direct_mode) {
        if (webkit_web_view_add_frame_displayed_callback)
            webkit_web_view_add_frame_displayed_callback(view, on_frame_displayed, NULL, NULL);
        else
            printf("  [direct] no webkit_web_view_add_frame_displayed_callback: frames are not counted\n");
    }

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

    if (g_phi_host) {
        WebKitSettings *settings = webkit_web_view_get_settings ? webkit_web_view_get_settings(view) : NULL;
        if (settings) {
            if (webkit_settings_set_allow_file_access_from_file_urls) {
                webkit_settings_set_allow_file_access_from_file_urls(settings, 1);
                printf("  [phi] enabled allow-file-access-from-file-urls\n");
            }
            if (webkit_settings_set_allow_universal_access_from_file_urls) {
                webkit_settings_set_allow_universal_access_from_file_urls(settings, 1);
                printf("  [phi] enabled allow-universal-access-from-file-urls\n");
            }
        }
        if (webkit_web_view_set_background_color) {
            double transparent[4] = {0.0, 0.0, 0.0, 0.0};
            webkit_web_view_set_background_color(view, transparent);
            printf("  [phi] transparent background set\n");
        } else {
            printf("  [phi] webkit_web_view_set_background_color missing\n");
        }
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

        if (getenv("TITAN_RENDER_MUTED")) { /* tests */
            void (*mute)(WebKitWebView*, int) = (void (*)(WebKitWebView*, int))dlsym(libwk, "webkit_web_view_set_is_muted");
            if (mute) mute(view, 1);
            printf("  [shell] muted: %s\n", mute ? "yes" : "NO");
        }

        /* TITAN_RENDER_APPS=<name,name,...>: let the home page ask the app manager about these
         * apps and switch them on (see on_script_message). */
        const char *apps_env = getenv("TITAN_RENDER_APPS");
        void *(*get_manager)(WebKitWebView*) = (void *(*)(WebKitWebView*))dlsym(libwk, "webkit_web_view_get_user_content_manager");
        int (*register_handler)(void*, const char*) = (int (*)(void*, const char*))dlsym(libwk, "webkit_user_content_manager_register_script_message_handler");
        webkit_javascript_result_get_js_value_p = (void *(*)(void*))dlsym(libwk, "webkit_javascript_result_get_js_value");
        jsc_value_is_string_p = (int (*)(void*))dlsym(libwk, "jsc_value_is_string");
        jsc_value_to_string_p = (char *(*)(void*))dlsym(libwk, "jsc_value_to_string");
        webkit_web_view_run_javascript_p = (void (*)(WebKitWebView*, const char*, void*, void*, void*))dlsym(libwk, "webkit_web_view_run_javascript");
        g_free_p = (void (*)(void*))dlsym(glib, "g_free");
        webkit_web_view_set_zoom_level_p = (void (*)(WebKitWebView*, double))dlsym(libwk, "webkit_web_view_set_zoom_level");
        if (getenv("TITAN_RENDER_NAM_APP")) unlink(LAUNCHED_APP_MARKER); /* a new shell: any app started from the last one is over */
        if (apps_env && *apps_env && strlen(apps_env) < sizeof g_apps - 3 && get_manager && register_handler
            && namapps_init("/mtd_apexe/board/lib/nlib/libnam.so", "/mtd_apexe/board/lib/nlib/libnpc.so") == 0) {
            snprintf(g_apps, sizeof g_apps, ",%s,", apps_env);
            void *manager = get_manager(view);
            if (manager && register_handler(manager, "titan")) {
                g_signal_connect_data(manager, "script-message-received::titan", (GCallback)on_script_message, NULL, NULL, 0);
                const char *token = getenv("TITAN_RENDER_SETTINGS_TOKEN");
                if (token) printf("  [shell] TV settings channel: %s\n", settings_start(token, 28471, on_settings_answer) == 0 ? "on" : "off");
                printf("  [shell] the home page may switch on: %s\n", apps_env);
            }
        }
    }

    /* Back on the remote goes to the previous page, unless the page handles the key itself
     * (preventDefault) or it is the home page. The TV's own UI page has its own Back. */
    if (!g_phi_host && view && webkit_user_script_new && webkit_user_content_manager_add_script) {
        void *(*get_ucm)(WebKitWebView*) = (void *(*)(WebKitWebView*))dlsym(libwk, "webkit_web_view_get_user_content_manager");
        char home[1024]; /* the home page's address as the inside of a JavaScript string */
        size_t used = 0;
        for (const char *c = test_url; *c && used < sizeof home - 8; c++) {
            if (*c == '"' || *c == '\\' || (unsigned char)*c < 0x20) used += (size_t)snprintf(home + used, 8, "\\x%02x", (unsigned char)*c);
            else home[used++] = *c;
        }
        home[used] = 0;
        char back_js[2048];
        snprintf(back_js, sizeof back_js,
            "(function () {"
            "  var home = \"%s\"; try { home = new URL(home).href; } catch (e) {}"
            "  function isBack(e) { return e.key === 'GoBack' || e.key === 'BrowserBack' || e.keyCode === 166; }"
            "  addEventListener('keydown', function (e) {"
            "    if (!isBack(e) || e.repeat || location.href === home) return;"
            "    setTimeout(function () { if (!e.defaultPrevented && history.length > 1) history.back(); }, 0);"
            "  });"
            "})();", home);
        void *ucm = get_ucm ? get_ucm(view) : NULL;
        void *script = ucm ? webkit_user_script_new(back_js, 1 /* TOP_FRAME */, 0 /* AT_DOCUMENT_START */, NULL, NULL) : NULL;
        if (script) webkit_user_content_manager_add_script(ucm, script);
        printf("  [shell] Back goes to the previous page: %s\n", script ? "on" : "off");
        /* Names for the remote's keys that TV browsers define and some TV apps count on. The numbers are
         * the ones WebKit gives our keys (see titan-keymap.c). */
        static const char key_names[] =
            "(function () { var k = { LEFT: 37, UP: 38, RIGHT: 39, DOWN: 40, ENTER: 13, BACK: 166, PLAY: 250, PAUSE: 19, STOP: 178,"
            "  FAST_FWD: 228, REWIND: 227, RED: 403, GREEN: 404, YELLOW: 405, BLUE: 406, PAGE_UP: 33, PAGE_DOWN: 34 }, n;"
            "  for (n = 0; n < 10; n++) k[n] = 48 + n;"
            "  for (n in k) if (!('VK_' + n in window)) window['VK_' + n] = k[n];"
            "})();";
        script = ucm ? webkit_user_script_new(key_names, 0 /* ALL_FRAMES */, 0 /* AT_DOCUMENT_START */, NULL, NULL) : NULL;
        if (script) webkit_user_content_manager_add_script(ucm, script);
    }

    g_home_url = test_url;
    webkit_web_view_load_uri(view, test_url);
    printf("  load_uri(%s)\n", test_url);

    /* Not in direct mode: there it would count as a frame. */
    if (wpe_view_backend_dispatch_frame_displayed && !direct_mode) {
        wpe_view_backend_dispatch_frame_displayed(wbackend);
        printf("  initial wpe_view_backend_dispatch_frame_displayed\n");
    }

    /* allow TIMEOUT_MS env override, default 20s */
    /* TITAN_RENDER_TIMEOUT_MS=0: no time limit (the run ends when appmgr sends BACKGROUND or
     * KILL, or on a signal). */
    unsigned timeout_ms = 20000;
    const char *env_t = getenv("TITAN_RENDER_TIMEOUT_MS");
    if (env_t && atoi(env_t) > 0) timeout_ms = atoi(env_t);
    int no_timeout = env_t && !strcmp(env_t, "0");
    g_loop = g_main_loop_new(NULL, 0);
    if (!no_timeout) g_timeout_add(timeout_ms, bail_on_timeout, g_loop);

    /* The remote: register with appmgr as an IPCKEY app (its nvt.app.ini entry). */
    const char *nam_app = getenv("TITAN_RENDER_NAM_APP");
    int nam_on = 0;
    if (direct_mode && nam_app && *nam_app && g_unix_fd_add) {
        const char *libnam = getenv("NAMKEYS_LIBNAM");
        const char *libnpc = getenv("NAMKEYS_LIBNPC");
        if (namkeys_start(nam_app, libnam ? libnam : "/mtd_apexe/board/lib/nlib/libnam.so",
                          libnpc ? libnpc : "/mtd_apexe/board/lib/nlib/libnpc.so") == 0) {
            nam_on = 1;
            g_unix_fd_add(namkeys_fd(), 1 | 8 | 16 /* G_IO_IN | G_IO_ERR | G_IO_HUP */, on_nam_readable, NULL);
            printf("\n[appmgr] registered as %s\n", nam_app);
            const char *fg = getenv("TITAN_RENDER_NAM_FG");
            if (fg && atoi(fg))
                printf("  request FOREGROUND -> %d\n", namkeys_request_state(NAMKEYS_STATE_FOREGROUND));
        } else {
            printf("\n[appmgr] namkeys_start(%s) failed: no remote input\n", nam_app);
        }
    }

    if (no_timeout) printf("\n[loop] run without a time limit...\n");
    else printf("\n[loop] run %u ms...\n", timeout_ms);
    g_main_loop_run(g_loop);
    g_main_loop_unref(g_loop);
    if (nam_on) {
        namkeys_request_state(NAMKEYS_STATE_BACKGROUND);
        namkeys_stop();
    }

    print_meminfo("end");
    printf("\n[done] total frames (EGL/wl/dmabuf/shm combined): %d\n", g_frame_count);
    return 0;
}

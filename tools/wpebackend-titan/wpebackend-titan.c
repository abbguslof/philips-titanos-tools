/* libWPEBackend-titan: a libwpe backend for the Philips/TitanOS TV
 * (Novatek NT72690, Mali-G52 with the vendor libmali, stock Weston 9).
 *
 * The web process renders straight to the TV's Weston, the way the stock
 * browser does: no nested compositor, no EGLImage export, no copy in the UI
 * process.
 *
 *  - get_native_display returns EGL_DEFAULT_DISPLAY and no EGL platform, so
 *    WebKit calls eglGetDisplay(EGL_DEFAULT_DISPLAY). With
 *    MALI_EGL_PLATFORM=wayland, libmali connects to Weston itself.
 *  - The native window is a Mali fbdev_window {u16 width, u16 height}, as the
 *    stock browser's libnative_egl passes it. libmali's window_surface_new
 *    reads its first word, does not see a wl_egl_window (0xdeadbeef or 1..10)
 *    and creates its own xdg_toplevel: title "<program>_seamless", app_id
 *    "order_<MALI_WAYLAND_ORDER>", size MALI_WAYLAND_WIDTH x
 *    MALI_WAYLAND_HEIGHT (default 1920x1080) whatever size WebKit asks for.
 *  - eglSwapBuffers paces itself on Weston's frame callbacks. frame_complete
 *    is dispatched on the compositing thread right after it returns.
 *  - Each rendered frame is reported to the UI process over the view's
 *    renderer host socket and dispatched there as frame_displayed.
 *
 * Environment:
 *   MALI_WAYLAND_WIDTH/HEIGHT  view size for wpe_view_backend_create() (UI process)
 *   WPE_TITAN_STATS=1          per-second frame timing on stderr (web process)
 */
#define _GNU_SOURCE
#include <wpe/wpe.h>
#include <wpe/wpe-egl.h>
#include <glib.h>
#include <glib-unix.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define EXPORT __attribute__((visibility("default")))
#define LOG(...) do { fprintf(stderr, "[wpe-titan] " __VA_ARGS__); fputc('\n', stderr); } while (0)

/* libmali's private window size when MALI_WAYLAND_WIDTH/HEIGHT are unset. */
#define MALI_DEFAULT_WIDTH  1920
#define MALI_DEFAULT_HEIGHT 1080

static uint32_t env_dimension(const char *name, uint32_t fallback)
{
    const char *value = getenv(name);
    if (!value || !*value)
        return fallback;
    char *end;
    errno = 0;
    long v = strtol(value, &end, 10);
    if (errno || *end || v < 1 || v > 16384) {
        LOG("ignoring %s=%s", name, value);
        return fallback;
    }
    return (uint32_t)v;
}

/* ---- UI process: view backend ------------------------------------------ */

struct titan_view;

/* The UI end of one web page's renderer host socket. */
struct titan_link {
    struct titan_view *view;
    int fd;
    GSource *source;
};

struct titan_view {
    struct wpe_view_backend *backend;
    uint32_t width, height;
    GMainContext *context;
    GSList *links;
    /* frame_displayed callbacks may destroy the view: while they run,
     * view_destroy only marks it and the dispatcher frees it on return. */
    int dispatching;
    gboolean destroyed;
};

struct titan_view_params {
    uint32_t width, height;
};

static void link_free(struct titan_link *link)
{
    g_source_destroy(link->source);
    g_source_unref(link->source);
    close(link->fd);
    g_free(link);
}

static void view_free(struct titan_view *view)
{
    g_slist_free_full(view->links, (GDestroyNotify)link_free);
    g_main_context_unref(view->context);
    g_free(view);
}

static gboolean link_readable(gint fd, GIOCondition condition, gpointer data)
{
    struct titan_link *link = data;
    struct titan_view *view = link->view;
    char frames[256];
    for (;;) {
        ssize_t n = recv(fd, frames, sizeof frames, MSG_DONTWAIT);
        if (n > 0) {
            view->dispatching++;
            for (ssize_t i = 0; i < n && !view->destroyed; i++)
                wpe_view_backend_dispatch_frame_displayed(view->backend);
            view->dispatching--;
            if (view->destroyed) {
                if (!view->dispatching)
                    view_free(view); /* also frees this link */
                return G_SOURCE_REMOVE;
            }
            continue;
        }
        if (n < 0 && errno == EINTR)
            continue;
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK) && !(condition & (G_IO_HUP | G_IO_ERR)))
            return G_SOURCE_CONTINUE;
        break; /* the web page's end is closed */
    }
    view->links = g_slist_remove(view->links, link);
    link_free(link);
    return G_SOURCE_REMOVE;
}

static void *view_create(void *params, struct wpe_view_backend *backend)
{
    const struct titan_view_params *p = params;
    struct titan_view *view = g_new0(struct titan_view, 1);
    view->backend = backend;
    view->width = p ? p->width : env_dimension("MALI_WAYLAND_WIDTH", MALI_DEFAULT_WIDTH);
    view->height = p ? p->height : env_dimension("MALI_WAYLAND_HEIGHT", MALI_DEFAULT_HEIGHT);
    view->context = g_main_context_ref_thread_default();
    return view;
}

static void view_destroy(void *data)
{
    struct titan_view *view = data;
    if (view->dispatching)
        view->destroyed = TRUE;
    else
        view_free(view);
}

static void view_initialize(void *data)
{
    struct titan_view *view = data;
    LOG("view %ux%u", view->width, view->height);
    wpe_view_backend_dispatch_set_size(view->backend, view->width, view->height);
}

/* Called for every web page WebKit creates for this view (also after a
 * process swap or a web process crash). */
static int view_get_renderer_host_fd(void *data)
{
    struct titan_view *view = data;
    int fds[2];
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, fds) != 0) {
        LOG("socketpair: %s", strerror(errno));
        return -1;
    }
    struct titan_link *link = g_new0(struct titan_link, 1);
    link->view = view;
    link->fd = fds[0];
    link->source = g_unix_fd_source_new(fds[0], G_IO_IN | G_IO_HUP | G_IO_ERR);
    g_source_set_callback(link->source, G_SOURCE_FUNC(link_readable), link, NULL);
    g_source_attach(link->source, view->context);
    view->links = g_slist_prepend(view->links, link);
    return fds[1];
}

static struct wpe_view_backend_interface view_interface = {
    .create = view_create,
    .destroy = view_destroy,
    .initialize = view_initialize,
    .get_renderer_host_fd = view_get_renderer_host_fd,
};

/* ---- UI process: renderer host ----------------------------------------- */

static void *host_create(void)
{
    return &view_interface; /* no state; any non-NULL value */
}

static void host_destroy(void *data)
{
}

/* The web process gets a valid descriptor; it has nothing to say on it. */
static int host_create_client(void *data)
{
    int fds[2];
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, fds) != 0) {
        LOG("socketpair: %s", strerror(errno));
        return -1;
    }
    close(fds[0]);
    return fds[1];
}

static struct wpe_renderer_host_interface host_interface = {
    .create = host_create,
    .destroy = host_destroy,
    .create_client = host_create_client,
};

/* ---- web process: renderer backend ------------------------------------- */

static void *renderer_create(int host_fd)
{
    if (host_fd >= 0)
        close(host_fd);
    const char *platform = getenv("MALI_EGL_PLATFORM");
    LOG("rendering through libmali to EGL_DEFAULT_DISPLAY, MALI_EGL_PLATFORM=%s",
        platform ? platform : "(unset)");
    if (!platform || strcmp(platform, "wayland") != 0)
        LOG("without MALI_EGL_PLATFORM=wayland (or libmali's seamless config) libmali opens no Weston window");
    return g_new0(int, 1);
}

static void renderer_destroy(void *data)
{
    g_free(data);
}

static EGLNativeDisplayType renderer_get_native_display(void *data)
{
    return (EGLNativeDisplayType)0; /* EGL_DEFAULT_DISPLAY */
}

static uint32_t renderer_get_platform(void *data)
{
    return 0; /* WebKit then calls eglGetDisplay() */
}

static struct wpe_renderer_backend_egl_interface renderer_interface = {
    .create = renderer_create,
    .destroy = renderer_destroy,
    .get_native_display = renderer_get_native_display,
    .get_platform = renderer_get_platform,
};

/* ---- web process: page target ------------------------------------------ */

/* Mali's fbdev native window. */
struct fbdev_window {
    uint16_t width;
    uint16_t height;
};

struct titan_target {
    struct wpe_renderer_backend_egl_target *target;
    int host_fd;
    struct fbdev_window window;
    GMainContext *context; /* the compositing thread's RunLoop */
    GSource *frame_complete;

    gboolean stats;
    gint64 render_start, period_start, busy_total, busy_max;
    unsigned frames;
};

/* Height >= 1 keeps the window's first word >= 0x10000, and both <= 16384
 * keep it below 0xdeadbeef, so libmali never takes it for a wl_egl_window. */
static uint16_t window_dimension(uint32_t value)
{
    if (value < 1)
        return 1;
    if (value > 16384)
        return 16384;
    return (uint16_t)value;
}

static void *target_create(struct wpe_renderer_backend_egl_target *target, int host_fd)
{
    struct titan_target *t = g_new0(struct titan_target, 1);
    t->target = target;
    t->host_fd = host_fd;
    const char *stats = getenv("WPE_TITAN_STATS");
    t->stats = stats && *stats && strcmp(stats, "0") != 0;
    return t;
}

static void target_destroy(void *data)
{
    struct titan_target *t = data;
    if (t->frame_complete) {
        g_source_destroy(t->frame_complete);
        g_source_unref(t->frame_complete);
    }
    if (t->context)
        g_main_context_unref(t->context);
    if (t->host_fd >= 0)
        close(t->host_fd);
    g_free(t);
}

static void target_initialize(void *data, void *backend_data, uint32_t width, uint32_t height)
{
    struct titan_target *t = data;
    t->window.width = window_dimension(width);
    t->window.height = window_dimension(height);
    if (!t->context)
        t->context = g_main_context_ref_thread_default();

    /* What libmali will size its window to (it reads these with strtol). */
    const char *mw = getenv("MALI_WAYLAND_WIDTH"), *mh = getenv("MALI_WAYLAND_HEIGHT");
    const char *order = getenv("MALI_WAYLAND_ORDER");
    long window_w = mw ? strtol(mw, NULL, 10) : MALI_DEFAULT_WIDTH;
    long window_h = mh ? strtol(mh, NULL, 10) : MALI_DEFAULT_HEIGHT;
    LOG("page %ux%u, libmali window %ldx%ld order %s", width, height, window_w, window_h,
        order ? order : "(default)");
    if (window_w != (long)width || window_h != (long)height)
        LOG("the page does not fill the window: give the view MALI_WAYLAND_WIDTH x MALI_WAYLAND_HEIGHT");
}

static EGLNativeWindowType target_get_native_window(void *data)
{
    struct titan_target *t = data;
    return (EGLNativeWindowType)(uintptr_t)&t->window;
}

static void target_resize(void *data, uint32_t width, uint32_t height)
{
    struct titan_target *t = data;
    t->window.width = window_dimension(width);
    t->window.height = window_dimension(height);
    LOG("page resized to %ux%u", width, height);
}

static void target_frame_will_render(void *data)
{
    struct titan_target *t = data;
    if (t->stats)
        t->render_start = g_get_monotonic_time();
}

static void stats_frame(struct titan_target *t)
{
    gint64 now = g_get_monotonic_time();
    gint64 busy = t->render_start ? now - t->render_start : 0;
    if (!t->period_start)
        t->period_start = now;
    t->frames++;
    t->busy_total += busy;
    if (busy > t->busy_max)
        t->busy_max = busy;
    gint64 elapsed = now - t->period_start;
    if (elapsed >= G_USEC_PER_SEC) {
        LOG("%.1f fps; paint+swap avg %.1f ms, max %.1f ms", t->frames * 1e6 / elapsed,
            t->busy_total / 1000.0 / t->frames, t->busy_max / 1000.0);
        t->period_start = now;
        t->frames = 0;
        t->busy_total = t->busy_max = 0;
    }
}

static gboolean dispatch_frame_complete(gpointer data)
{
    struct titan_target *t = data;
    g_source_unref(t->frame_complete);
    t->frame_complete = NULL;
    wpe_renderer_backend_egl_target_dispatch_frame_complete(t->target);
    return G_SOURCE_REMOVE;
}

/* Called after eglSwapBuffers, from inside ThreadedCompositor::renderLayerTree. */
static void target_frame_rendered(void *data)
{
    struct titan_target *t = data;
    if (t->stats)
        stats_frame(t);

    if (t->host_fd >= 0) {
        /* Never block the compositor on the UI process: drop the
         * notification if it is not reading, stop if it is gone. */
        static const char frame = 'f';
        ssize_t n;
        do
            n = send(t->host_fd, &frame, 1, MSG_DONTWAIT | MSG_NOSIGNAL);
        while (n < 0 && errno == EINTR);
        if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
            close(t->host_fd);
            t->host_fd = -1;
        }
    }

    if (t->frame_complete)
        return;
    t->frame_complete = g_idle_source_new();
    g_source_set_priority(t->frame_complete, G_PRIORITY_DEFAULT);
    g_source_set_callback(t->frame_complete, dispatch_frame_complete, t, NULL);
    g_source_attach(t->frame_complete, t->context);
}

static void target_deinitialize(void *data)
{
}

static struct wpe_renderer_backend_egl_target_interface target_interface = {
    .create = target_create,
    .destroy = target_destroy,
    .initialize = target_initialize,
    .get_native_window = target_get_native_window,
    .resize = target_resize,
    .frame_will_render = target_frame_will_render,
    .frame_rendered = target_frame_rendered,
    .deinitialize = target_deinitialize,
};

/* ---- web process: offscreen target ------------------------------------- */

/* No window: one would make libmali open a second visible toplevel. WebKit
 * then uses a surfaceless or pbuffer context. */
static void *offscreen_create(void)
{
    return &target_interface; /* no state; any non-NULL value */
}

static void offscreen_destroy(void *data)
{
}

static void offscreen_initialize(void *data, void *backend_data)
{
}

static EGLNativeWindowType offscreen_get_native_window(void *data)
{
    return (EGLNativeWindowType)0;
}

static struct wpe_renderer_backend_egl_offscreen_target_interface offscreen_interface = {
    .create = offscreen_create,
    .destroy = offscreen_destroy,
    .initialize = offscreen_initialize,
    .get_native_window = offscreen_get_native_window,
};

/* ---- exports ------------------------------------------------------------ */

static void *load_object(const char *name)
{
    if (!strcmp(name, "_wpe_renderer_host_interface"))
        return &host_interface;
    if (!strcmp(name, "_wpe_renderer_backend_egl_interface"))
        return &renderer_interface;
    if (!strcmp(name, "_wpe_renderer_backend_egl_target_interface"))
        return &target_interface;
    if (!strcmp(name, "_wpe_renderer_backend_egl_offscreen_target_interface"))
        return &offscreen_interface;
    if (!strcmp(name, "_wpe_view_backend_interface"))
        return &view_interface;
    return NULL;
}

EXPORT struct wpe_loader_interface _wpe_loader_interface = {
    .load_object = load_object,
};

/* A view backend whose page is width x height. Use the size libmali gives
 * its window: MALI_WAYLAND_WIDTH x MALI_WAYLAND_HEIGHT. */
EXPORT struct wpe_view_backend *wpe_view_backend_titan_create(uint32_t width, uint32_t height)
{
    struct titan_view_params params = { width, height };
    return wpe_view_backend_create_with_backend_interface(&view_interface, &params);
}

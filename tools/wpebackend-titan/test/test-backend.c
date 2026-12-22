/* Host tests for libWPEBackend-titan.
 *
 * The backend is driven through the real libwpe 1.14.0 API, in the order and
 * on the threads/contexts WebKit 2.42.5 uses:
 *   UI process:  wpe_loader_init, wpe_renderer_host_create_client,
 *                view backend create -> set client -> initialize -> get_renderer_host_fd
 *   web process: wpe_renderer_backend_egl_create(host client fd),
 *                target create(dup of the view's fd) -> set client -> initialize
 *                (on the compositing thread, its RunLoop context thread-default),
 *                then per frame: frame_will_render, eglSwapBuffers, frame_rendered,
 *                and the next frame only after frame_complete.
 * No EGL is involved: libmali is not available on the host.
 *
 * Usage: test-backend /absolute/path/to/libWPEBackend-titan.so
 */
#define _GNU_SOURCE
#include <wpe/wpe.h>
#include <wpe/wpe-egl.h>
#include <glib.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static int g_failures;
#define CHECK(cond, ...) do { if (!(cond)) { g_failures++;                       \
        fprintf(stderr, "FAIL %s:%d: %s: ", __func__, __LINE__, #cond);          \
        fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

static const char *g_backend_path;
static void *g_backend;

static int fd_is_open(int fd)
{
    return fcntl(fd, F_GETFD) != -1 || errno != EBADF;
}

/* Dispatch everything ready on ctx without blocking. Returns the number of
 * dispatching iterations; DRAIN_LIMIT means a source never stops firing. */
#define DRAIN_LIMIT 1000
static int drain(GMainContext *ctx)
{
    int n = 0;
    while (n < DRAIN_LIMIT && g_main_context_iteration(ctx, FALSE))
        n++;
    return n;
}

/* ---- web process side rig ---------------------------------------------- */

struct frames {
    int complete;
};

static void on_frame_complete(void *data)
{
    ((struct frames *)data)->complete++;
}

static const struct wpe_renderer_backend_egl_target_client s_target_client = {
    .frame_complete = on_frame_complete,
};

struct rig {
    struct wpe_renderer_backend_egl_target *target;
    GMainContext *ctx; /* stands in for the compositing thread's RunLoop context */
    struct frames frames;
};

static void rig_init(struct rig *r, struct wpe_renderer_backend_egl *renderer, int host_fd,
                     uint32_t width, uint32_t height)
{
    memset(r, 0, sizeof *r);
    r->ctx = g_main_context_new();
    g_main_context_push_thread_default(r->ctx);
    r->target = wpe_renderer_backend_egl_target_create(host_fd);
    if (r->target) {
        wpe_renderer_backend_egl_target_set_client(r->target, &s_target_client, &r->frames);
        wpe_renderer_backend_egl_target_initialize(r->target, renderer, width, height);
    }
    g_main_context_pop_thread_default(r->ctx);
}

/* What ThreadedCompositor::renderLayerTree does around eglSwapBuffers. */
static void rig_render(struct rig *r)
{
    wpe_renderer_backend_egl_target_frame_will_render(r->target);
    wpe_renderer_backend_egl_target_frame_rendered(r->target);
}

static void rig_fini(struct rig *r)
{
    if (r->target)
        wpe_renderer_backend_egl_target_destroy(r->target);
    drain(r->ctx);
    g_main_context_unref(r->ctx);
}

/* ---- UI process side helpers ------------------------------------------ */

struct view_events {
    int set_size_calls;
    uint32_t width, height;
    int frames_displayed;
};

static void on_set_size(void *data, uint32_t width, uint32_t height)
{
    struct view_events *ev = data;
    ev->set_size_calls++;
    ev->width = width;
    ev->height = height;
}

static void on_frame_displayed(void *data)
{
    ((struct view_events *)data)->frames_displayed++;
}

static const struct wpe_view_backend_client s_view_client = {
    .set_size = on_set_size,
    .frame_displayed = on_frame_displayed,
};

typedef struct wpe_view_backend *(*titan_create_fn)(uint32_t, uint32_t);

static titan_create_fn titan_create(void)
{
    return (titan_create_fn)dlsym(g_backend, "wpe_view_backend_titan_create");
}

/* WPEView's constructor: set the backend client, then initialize. */
static struct wpe_view_backend *view_start(struct wpe_view_backend *view, struct view_events *ev)
{
    memset(ev, 0, sizeof *ev);
    wpe_view_backend_set_backend_client(view, &s_view_client, ev);
    wpe_view_backend_initialize(view);
    return view;
}

/* ---- tests -------------------------------------------------------------- */

static void test_loader_selects_backend(void)
{
    CHECK(wpe_loader_init(g_backend_path), "wpe_loader_init(%s) failed", g_backend_path);
    const char *name = wpe_loader_get_loaded_implementation_library_name();
    /* WebKit hands this name to the web process, which loads the same library. */
    CHECK(name && !strcmp(name, g_backend_path), "loaded name is %s", name ? name : "(null)");
    g_backend = dlopen(g_backend_path, RTLD_NOW | RTLD_NOLOAD);
    CHECK(g_backend, "backend not loaded: %s", dlerror());
}

static void test_unknown_objects_are_null(void)
{
    const struct wpe_loader_interface *loader = dlsym(g_backend, "_wpe_loader_interface");
    CHECK(loader && loader->load_object, "no _wpe_loader_interface");
    if (!loader || !loader->load_object)
        return;
    CHECK(!loader->load_object("_wpe_pasteboard_interface"),
          "libwpe must fall back to its generic pasteboard");
    CHECK(!loader->load_object("_no_such_object"), "unknown name");
}

static void test_view_sets_size_on_initialize(void)
{
    titan_create_fn create = titan_create();
    CHECK(create, "wpe_view_backend_titan_create is not exported");
    if (!create)
        return;
    struct view_events ev;
    struct wpe_view_backend *view = view_start(create(1280, 720), &ev);
    CHECK(ev.set_size_calls == 1 && ev.width == 1280 && ev.height == 720,
          "set_size calls=%d size=%ux%u", ev.set_size_calls, ev.width, ev.height);
    wpe_view_backend_destroy(view);
}

static void test_generic_view_size_follows_mali_window(void)
{
    /* libmali sizes its private window from MALI_WAYLAND_WIDTH/HEIGHT
     * (default 1920x1080) whatever WebKit asks for, so the view must match. */
    struct view_events ev;
    setenv("MALI_WAYLAND_WIDTH", "1280", 1);
    setenv("MALI_WAYLAND_HEIGHT", "720", 1);
    struct wpe_view_backend *view = wpe_view_backend_create();
    CHECK(view, "wpe_view_backend_create returned NULL");
    if (view) {
        view_start(view, &ev);
        CHECK(ev.width == 1280 && ev.height == 720, "size %ux%u", ev.width, ev.height);
        wpe_view_backend_destroy(view);
    }
    unsetenv("MALI_WAYLAND_WIDTH");
    unsetenv("MALI_WAYLAND_HEIGHT");
    view = wpe_view_backend_create();
    if (view) {
        view_start(view, &ev);
        CHECK(ev.width == 1920 && ev.height == 1080, "default size %ux%u", ev.width, ev.height);
        wpe_view_backend_destroy(view);
    }
}

static void test_renderer_uses_default_display(void)
{
    int fd = wpe_renderer_host_create_client();
    CHECK(fd >= 0 && fd_is_open(fd), "renderer host client fd %d", fd);
    struct wpe_renderer_backend_egl *renderer = wpe_renderer_backend_egl_create(fd);
    CHECK(renderer, "renderer backend");
    if (!renderer)
        return;
    /* EGL_DEFAULT_DISPLAY and no platform: WebKit then calls
     * eglGetDisplay(EGL_DEFAULT_DISPLAY), libmali's private-display path. */
    CHECK(wpe_renderer_backend_egl_get_native_display(renderer) == (EGLNativeDisplayType)0,
          "native display is not EGL_DEFAULT_DISPLAY");
    CHECK(wpe_renderer_backend_egl_get_platform(renderer) == 0, "EGL platform should be 0");
    wpe_renderer_backend_egl_destroy(renderer);
    CHECK(!fd_is_open(fd), "host client fd %d leaked (WebKit hands over ownership)", fd);
}

static void test_native_window_selects_private_window(struct wpe_renderer_backend_egl *renderer)
{
    /* libmali's window_surface_new reads the first 32-bit word of the native
     * window: 0xdeadbeef or 1..10 means "a real wl_egl_window"; anything else
     * gets libmali's private xdg_toplevel, as the stock browser does. */
    static const uint32_t sizes[][2] = {
        { 1920, 1080 }, { 1280, 720 }, { 1, 1 }, { 5, 0 }, { 0, 0 }, { 65535, 65535 }, { 100000, 7 },
    };
    for (size_t i = 0; i < G_N_ELEMENTS(sizes); i++) {
        struct rig r;
        rig_init(&r, renderer, -1, sizes[i][0], sizes[i][1]);
        CHECK(r.target, "target create");
        if (!r.target)
            continue;
        EGLNativeWindowType window = wpe_renderer_backend_egl_target_get_native_window(r.target);
        CHECK(window, "%ux%u: no native window", sizes[i][0], sizes[i][1]);
        if (window) {
            uint32_t word;
            memcpy(&word, (const void *)window, sizeof word);
            CHECK(word != 0xdeadbeefu && !(word >= 1 && word <= 10),
                  "%ux%u: first word 0x%x would be taken for a wl_egl_window",
                  sizes[i][0], sizes[i][1], word);
        }
        rig_fini(&r);
    }

    /* The stock browser's libnative_egl passes a Mali fbdev_window {u16 w, u16 h}. */
    struct rig r;
    rig_init(&r, renderer, -1, 1920, 1080);
    EGLNativeWindowType window = r.target ? wpe_renderer_backend_egl_target_get_native_window(r.target) : 0;
    if (window) {
        uint16_t fb[2];
        memcpy(fb, (const void *)window, sizeof fb);
        CHECK(fb[0] == 1920 && fb[1] == 1080, "fbdev_window reads %ux%u", fb[0], fb[1]);
        wpe_renderer_backend_egl_target_resize(r.target, 1280, 720);
        CHECK(wpe_renderer_backend_egl_target_get_native_window(r.target) == window,
              "the window handle must stay put: libmali may keep the pointer");
        memcpy(fb, (const void *)window, sizeof fb);
        CHECK(fb[0] == 1280 && fb[1] == 720, "after resize fbdev_window reads %ux%u", fb[0], fb[1]);
    }
    rig_fini(&r);
}

static void test_frame_complete_follows_each_frame(struct wpe_renderer_backend_egl *renderer)
{
    struct rig r;
    rig_init(&r, renderer, -1, 1920, 1080);
    if (!r.target)
        return;
    rig_render(&r);
    /* frame_rendered runs inside ThreadedCompositor::renderLayerTree. */
    CHECK(r.frames.complete == 0, "frame_complete dispatched from inside frame_rendered");
    drain(g_main_context_default());
    CHECK(r.frames.complete == 0, "frame_complete dispatched on the wrong (default) context");
    drain(r.ctx);
    CHECK(r.frames.complete == 1, "expected one frame_complete, got %d", r.frames.complete);
    drain(r.ctx);
    CHECK(r.frames.complete == 1, "spurious frame_complete, got %d", r.frames.complete);
    for (int i = 0; i < 5; i++) {
        rig_render(&r);
        drain(r.ctx);
    }
    CHECK(r.frames.complete == 6, "expected 6 frame_complete, got %d", r.frames.complete);
    rig_fini(&r);
}

static void test_destroy_cancels_pending_frame_complete(struct wpe_renderer_backend_egl *renderer)
{
    struct rig r;
    rig_init(&r, renderer, -1, 1920, 1080);
    if (!r.target)
        return;
    rig_render(&r);
    wpe_renderer_backend_egl_target_destroy(r.target);
    r.target = NULL;
    drain(r.ctx);
    CHECK(r.frames.complete == 0, "frame_complete after the target was destroyed");
    rig_fini(&r);
}

static void test_frames_reach_view_as_frame_displayed(struct wpe_renderer_backend_egl *renderer)
{
    titan_create_fn create = titan_create();
    if (!create)
        return;
    struct view_events ev;
    struct wpe_view_backend *view = view_start(create(1920, 1080), &ev);
    int fd = wpe_view_backend_get_renderer_host_fd(view);
    CHECK(fd >= 0, "renderer host fd %d", fd);
    struct rig r;
    rig_init(&r, renderer, fd, 1920, 1080); /* WebKit passes this fd to the web process */
    for (int i = 0; i < 3; i++) {
        rig_render(&r);
        drain(r.ctx);
    }
    drain(g_main_context_default()); /* the view lives on the UI main context */
    CHECK(ev.frames_displayed == 3, "expected 3 frame_displayed, got %d", ev.frames_displayed);

    rig_fini(&r); /* the web process goes away */
    int n = drain(g_main_context_default());
    CHECK(n < DRAIN_LIMIT, "the UI side keeps dispatching after the web process closed its end");
    wpe_view_backend_destroy(view);
}

static void test_stalled_ui_does_not_block_rendering(struct wpe_renderer_backend_egl *renderer)
{
    titan_create_fn create = titan_create();
    if (!create)
        return;
    struct view_events ev;
    struct wpe_view_backend *view = view_start(create(1920, 1080), &ev);
    int fd = wpe_view_backend_get_renderer_host_fd(view);
    struct rig r;
    rig_init(&r, renderer, fd, 1920, 1080);
    if (!r.target) {
        wpe_view_backend_destroy(view);
        return;
    }
    alarm(20); /* a blocking write would hang here: SIGALRM fails the run */
    const int frames = 20000; /* far more than a unix socket buffers */
    for (int i = 0; i < frames; i++) {
        rig_render(&r);
        drain(r.ctx);
    }
    CHECK(r.frames.complete == frames, "expected %d frame_complete, got %d", frames, r.frames.complete);

    /* The UI process may go away first; the web process must not die of SIGPIPE. */
    wpe_view_backend_destroy(view);
    rig_render(&r);
    drain(r.ctx);
    alarm(0);
    CHECK(r.frames.complete == frames + 1, "rendering after the view went away");
    rig_fini(&r);
}

struct destroying_view {
    struct view_events ev; /* first: on_set_size casts to it */
    struct wpe_view_backend *view;
};

static void on_frame_displayed_destroy(void *data)
{
    struct destroying_view *d = data;
    d->ev.frames_displayed++;
    if (d->view) {
        struct wpe_view_backend *view = d->view;
        d->view = NULL;
        wpe_view_backend_destroy(view);
    }
}

static const struct wpe_view_backend_client s_destroying_client = {
    .set_size = on_set_size,
    .frame_displayed = on_frame_displayed_destroy,
};

static void test_view_destroyed_from_frame_displayed(struct wpe_renderer_backend_egl *renderer)
{
    /* An embedder may tear the view down from a frame-displayed callback
     * while more notifications are queued behind it. */
    titan_create_fn create = titan_create();
    if (!create)
        return;
    struct destroying_view d = { .view = create(1920, 1080) };
    wpe_view_backend_set_backend_client(d.view, &s_destroying_client, &d);
    wpe_view_backend_initialize(d.view);
    int fd = wpe_view_backend_get_renderer_host_fd(d.view);
    struct rig r;
    rig_init(&r, renderer, fd, 1920, 1080);
    for (int i = 0; i < 3; i++) {
        rig_render(&r);
        drain(r.ctx);
    }
    drain(g_main_context_default());
    CHECK(!d.view, "frame_displayed never arrived");
    CHECK(d.ev.frames_displayed == 1, "%d frame_displayed after the view was destroyed",
          d.ev.frames_displayed - 1);
    rig_render(&r);
    drain(r.ctx);
    rig_fini(&r);
}

static void test_offscreen_target_has_no_window(struct wpe_renderer_backend_egl *renderer)
{
    /* A window here would make libmali open a second visible toplevel; with no
     * window WebKit falls back to a surfaceless or pbuffer context. */
    struct wpe_renderer_backend_egl_offscreen_target *offscreen =
        wpe_renderer_backend_egl_offscreen_target_create();
    if (!offscreen)
        return;
    wpe_renderer_backend_egl_offscreen_target_initialize(offscreen, renderer);
    CHECK(!wpe_renderer_backend_egl_offscreen_target_get_native_window(offscreen),
          "offscreen target returned a native window");
    wpe_renderer_backend_egl_offscreen_target_destroy(offscreen);
}

int main(int argc, char **argv)
{
    if (argc != 2 || argv[1][0] != '/') {
        fprintf(stderr, "usage: %s /absolute/path/to/libWPEBackend-titan.so\n", argv[0]);
        return 2;
    }
    g_backend_path = argv[1];

    test_loader_selects_backend();
    if (!g_backend)
        return 1;
    test_unknown_objects_are_null();
    test_view_sets_size_on_initialize();
    test_generic_view_size_follows_mali_window();
    test_renderer_uses_default_display();

    struct wpe_renderer_backend_egl *renderer = wpe_renderer_backend_egl_create(wpe_renderer_host_create_client());
    CHECK(renderer, "renderer backend");
    if (renderer) {
        test_native_window_selects_private_window(renderer);
        test_frame_complete_follows_each_frame(renderer);
        test_destroy_cancels_pending_frame_complete(renderer);
        test_frames_reach_view_as_frame_displayed(renderer);
        test_stalled_ui_does_not_block_rendering(renderer);
        test_view_destroyed_from_frame_displayed(renderer);
        test_offscreen_target_has_no_window(renderer);
        wpe_renderer_backend_egl_destroy(renderer);
    }

    if (g_failures) {
        fprintf(stderr, "%d check(s) failed\n", g_failures);
        return 1;
    }
    printf("all backend tests passed\n");
    return 0;
}

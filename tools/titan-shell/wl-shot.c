/* wl-shot — capture what the stock Weston is compositing, as a binary PPM.
 *
 * Uses the weston_screenshooter interface. The TV's Weston is started with
 * --debug, which opens that interface to every client; on a compositor
 * without it the request is refused with a protocol error.
 *
 * Only the graphics plane Weston composites is captured. Video the firmware
 * puts on a hardware plane underneath does not appear.
 *
 * Usage: wl-shot OUTPUT.ppm
 */

#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <wayland-client.h>

/* weston-screenshooter.xml, written out by hand: one request
 * shoot(output, buffer) and one event done(). */
static const struct wl_interface *shoot_types[] = { &wl_output_interface, &wl_buffer_interface };
static const struct wl_message shooter_requests[] = { { "shoot", "oo", shoot_types } };
static const struct wl_message shooter_events[]   = { { "done", "", NULL } };
static const struct wl_interface shooter_interface = {
    "weston_screenshooter", 1, 1, shooter_requests, 1, shooter_events
};

struct state {
    struct wl_shm    *shm;
    struct wl_output *output;
    struct wl_proxy  *shooter;
    int width, height;
    int done;
};

static void on_global(void *data, struct wl_registry *registry, uint32_t name,
                      const char *interface, uint32_t version) {
    struct state *s = data;
    (void)version;
    if (!strcmp(interface, "wl_shm"))
        s->shm = wl_registry_bind(registry, name, &wl_shm_interface, 1);
    else if (!strcmp(interface, "wl_output") && !s->output)
        s->output = wl_registry_bind(registry, name, &wl_output_interface, 1);
    else if (!strcmp(interface, "weston_screenshooter"))
        s->shooter = wl_registry_bind(registry, name, &shooter_interface, 1);
}
static void on_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
    (void)data; (void)registry; (void)name;
}
static const struct wl_registry_listener registry_listener = { on_global, on_global_remove };

static void on_geometry(void *data, struct wl_output *output, int32_t x, int32_t y,
                        int32_t pw, int32_t ph, int32_t subpixel,
                        const char *make, const char *model, int32_t transform) {
    (void)data; (void)output; (void)x; (void)y; (void)pw; (void)ph;
    (void)subpixel; (void)make; (void)model; (void)transform;
}
static void on_mode(void *data, struct wl_output *output, uint32_t flags,
                    int32_t width, int32_t height, int32_t refresh) {
    struct state *s = data;
    (void)output; (void)refresh;
    if (flags & WL_OUTPUT_MODE_CURRENT) {
        s->width = width;
        s->height = height;
    }
}
static const struct wl_output_listener output_listener = {
    .geometry = on_geometry,
    .mode = on_mode,
};

struct shooter_listener { void (*done)(void *data, struct wl_proxy *shooter); };
static void on_done(void *data, struct wl_proxy *shooter) {
    (void)shooter;
    ((struct state *)data)->done = 1;
}
static const struct shooter_listener shooter_listener = { on_done };

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s OUTPUT.ppm\n", argv[0]);
        return 2;
    }
    struct state s = { 0 };
    struct wl_display *display = wl_display_connect(NULL);
    if (!display) {
        fprintf(stderr, "cannot connect to the Wayland display\n");
        return 1;
    }
    struct wl_registry *registry = wl_display_get_registry(display);
    wl_registry_add_listener(registry, &registry_listener, &s);
    wl_display_roundtrip(display);
    if (!s.shm || !s.output || !s.shooter) {
        fprintf(stderr, "missing global: shm=%p output=%p screenshooter=%p\n",
                (void *)s.shm, (void *)s.output, (void *)s.shooter);
        return 1;
    }
    wl_output_add_listener(s.output, &output_listener, &s);
    wl_display_roundtrip(display);
    if (s.width <= 0 || s.height <= 0) {
        fprintf(stderr, "no current output mode\n");
        return 1;
    }

    int stride = s.width * 4;
    size_t size = (size_t)stride * s.height;
    int fd = memfd_create("wl-shot", 0);
    if (fd < 0 || ftruncate(fd, size) != 0) {
        perror("shm buffer");
        return 1;
    }
    uint8_t *pixels = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (pixels == MAP_FAILED) {
        perror("mmap");
        return 1;
    }
    struct wl_shm_pool *pool = wl_shm_create_pool(s.shm, fd, size);
    struct wl_buffer *buffer = wl_shm_pool_create_buffer(pool, 0, s.width, s.height, stride,
                                                         WL_SHM_FORMAT_XRGB8888);

    wl_proxy_add_listener(s.shooter, (void (**)(void))&shooter_listener, &s);
    wl_proxy_marshal(s.shooter, 0 /* shoot */, s.output, buffer);
    while (!s.done) {
        if (wl_display_dispatch(display) < 0) {
            fprintf(stderr, "the compositor refused the capture (protocol error %d)\n",
                    wl_display_get_error(display));
            return 1;
        }
    }

    FILE *out = fopen(argv[1], "wb");
    if (!out) {
        perror(argv[1]);
        return 1;
    }
    fprintf(out, "P6\n%d %d\n255\n", s.width, s.height);
    uint8_t *row = malloc((size_t)s.width * 3);
    for (int y = 0; y < s.height; y++) {
        const uint8_t *src = pixels + (size_t)y * stride;  /* B, G, R, X */
        for (int x = 0; x < s.width; x++) {
            row[x * 3 + 0] = src[x * 4 + 2];
            row[x * 3 + 1] = src[x * 4 + 1];
            row[x * 3 + 2] = src[x * 4 + 0];
        }
        fwrite(row, 3, s.width, out);
    }
    free(row);
    fclose(out);
    fprintf(stderr, "captured %dx%d\n", s.width, s.height);
    wl_display_disconnect(display);
    return 0;
}

/* present.c — puts the frames WPE exports on the TV's panel.
 *
 * titan-shell-render is a client of the TV's stock Weston. This file gives
 * it a window there, draws each exported EGLImage into the window with
 * GLES2, and stacks the window above the stock UI through its window class.
 *
 * Unlike the rest of the harness this file includes the real Wayland, EGL
 * and GLES headers, so the binary links against those libraries. On the TV
 * they resolve to the firmware's libwayland and, through the mali_shim
 * symlinks, to Mali: the same instances the main file's dlopen calls get.
 */

#define _GNU_SOURCE
#include "present.h"

#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <wayland-client.h>
#include <wayland-egl.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>

/* Z-order on this TV: the vendor's libweston-desktop parses "order_<n>" out of a
 * toplevel's class / app id and stacks the window accordingly.  New windows get
 * order 3, the stock UI sits at 5.  See apply_order(). */
static struct {
    struct wl_display       *display;
    struct wl_compositor    *compositor;
    struct wl_shell         *shell;
    struct wl_surface       *surface;
    struct wl_shell_surface *shell_surface;
    struct wl_egl_window    *window;
    EGLDisplay egl;
    EGLContext context;
    EGLSurface egl_surface;
    GLuint     program;
    GLuint     texture;
    void     (*image_target_texture)(GLenum target, GLeglImageOES image);
    void     (*frame_presented)(void);
    int        width, height, order;
    unsigned   frames;
} P;

/* ---------------------------------------------------------------- Wayland */

static void on_global(void *data, struct wl_registry *registry, uint32_t name,
                      const char *interface, uint32_t version) {
    (void)data; (void)version;
    if (!strcmp(interface, "wl_compositor"))
        P.compositor = wl_registry_bind(registry, name, &wl_compositor_interface, 1);
    else if (!strcmp(interface, "wl_shell"))
        P.shell = wl_registry_bind(registry, name, &wl_shell_interface, 1);
}
static void on_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
    (void)data; (void)registry; (void)name;
}
static const struct wl_registry_listener registry_listener = { on_global, on_global_remove };

static void on_ping(void *data, struct wl_shell_surface *shell_surface, uint32_t serial) {
    (void)data;
    wl_shell_surface_pong(shell_surface, serial);
}
static void on_configure(void *data, struct wl_shell_surface *shell_surface,
                         uint32_t edges, int32_t width, int32_t height) {
    (void)data; (void)shell_surface; (void)edges; (void)width; (void)height;
}
static void on_popup_done(void *data, struct wl_shell_surface *shell_surface) {
    (void)data; (void)shell_surface;
}
static const struct wl_shell_surface_listener shell_surface_listener = {
    on_ping, on_configure, on_popup_done
};

/* The compositor stores the order in the window's view, which exists only once the
 * window has content: so this is sent right after the first frame is committed (the
 * firmware's own clients do the same).  Measured: sent before the first commit, the
 * class is recorded but the order stays at the default 3. */
static void apply_order(void) {
    if (P.order < 0) return;
    char window_class[32];
    snprintf(window_class, sizeof window_class, "order_%d", P.order);
    wl_shell_surface_set_class(P.shell_surface, window_class);
    printf("  [present] window order %d\n", P.order);
}

static void on_frame_done(void *data, struct wl_callback *callback, uint32_t time) {
    (void)data; (void)time;
    wl_callback_destroy(callback);
    if (P.frame_presented) P.frame_presented();
}
static const struct wl_callback_listener frame_listener = { on_frame_done };

/* TITAN_RENDER_ALPHA=1 keeps the page's alpha, so that a hole punched for video
 * (transparent black) stays transparent and the TV's video plane shows through. */
static int keep_alpha(void) {
    const char *value = getenv("TITAN_RENDER_ALPHA");
    return value && atoi(value) != 0;
}

/* --------------------------------------------------------------------- GL */

static GLuint compile(GLenum type, const char *source) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[256] = "";
        glGetShaderInfoLog(shader, sizeof log, NULL, log);
        fprintf(stderr, "[present] shader compile failed: %s\n", log);
        return 0;
    }
    return shader;
}

static int setup_gl(void) {
    /* The exported image has its first row at the top, so the top of the
     * window samples v = 0. By default the page is drawn opaque whatever its alpha. */
    static const char vertex_source[] =
        "attribute vec2 pos;\n"
        "attribute vec2 uv;\n"
        "varying vec2 v_uv;\n"
        "void main() { v_uv = uv; gl_Position = vec4(pos, 0.0, 1.0); }\n";
    static const char fragment_source[] =
        "precision mediump float;\n"
        "uniform sampler2D tex;\n"
        "varying vec2 v_uv;\n"
        "void main() { gl_FragColor = vec4(texture2D(tex, v_uv).rgb, 1.0); }\n";
    static const char fragment_source_alpha[] =
        "precision mediump float;\n"
        "uniform sampler2D tex;\n"
        "varying vec2 v_uv;\n"
        "void main() { gl_FragColor = texture2D(tex, v_uv); }\n";
    int use_alpha = keep_alpha();
    static const GLfloat vertices[] = {
        /* pos        uv */
        -1.0f,  1.0f, 0.0f, 0.0f,
         1.0f,  1.0f, 1.0f, 0.0f,
        -1.0f, -1.0f, 0.0f, 1.0f,
         1.0f, -1.0f, 1.0f, 1.0f,
    };

    GLuint vs = compile(GL_VERTEX_SHADER, vertex_source);
    GLuint fs = compile(GL_FRAGMENT_SHADER, use_alpha ? fragment_source_alpha : fragment_source);
    if (use_alpha) fprintf(stderr, "[present] keeping page alpha (hole-punch mode)\n");
    if (!vs || !fs) return -1;
    P.program = glCreateProgram();
    glAttachShader(P.program, vs);
    glAttachShader(P.program, fs);
    glBindAttribLocation(P.program, 0, "pos");
    glBindAttribLocation(P.program, 1, "uv");
    glLinkProgram(P.program);
    GLint ok = 0;
    glGetProgramiv(P.program, GL_LINK_STATUS, &ok);
    if (!ok) {
        fprintf(stderr, "[present] shader link failed\n");
        return -1;
    }
    glUseProgram(P.program);
    glUniform1i(glGetUniformLocation(P.program, "tex"), 0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), vertices);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), vertices + 2);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);

    glGenTextures(1, &P.texture);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, P.texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glDisable(GL_BLEND);
    glViewport(0, 0, P.width, P.height);
    return 0;
}

/* -------------------------------------------------------------------- API */

int present_init(void *wl_display, void *egl_display, int width, int height, int order,
                 void (*frame_presented)(void)) {
    memset(&P, 0, sizeof P);
    P.display = wl_display;
    P.egl = egl_display;
    P.width = width;
    P.height = height;
    P.order = order;
    P.frame_presented = frame_presented;

    struct wl_registry *registry = wl_display_get_registry(P.display);
    wl_registry_add_listener(registry, &registry_listener, NULL);
    wl_display_roundtrip(P.display);
    if (!P.compositor || !P.shell) {
        fprintf(stderr, "[present] compositor lacks wl_compositor or wl_shell\n");
        return -1;
    }

    static const EGLint config_attribs[] = {
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_NONE
    };
    static const EGLint context_attribs[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
    EGLConfig config;
    EGLint count = 0;
    if (!eglChooseConfig(P.egl, config_attribs, &config, 1, &count) || count < 1) {
        fprintf(stderr, "[present] no EGL config (0x%x)\n", eglGetError());
        return -1;
    }
    eglBindAPI(EGL_OPENGL_ES_API);
    P.context = eglCreateContext(P.egl, config, EGL_NO_CONTEXT, context_attribs);
    if (P.context == EGL_NO_CONTEXT) {
        fprintf(stderr, "[present] eglCreateContext failed (0x%x)\n", eglGetError());
        return -1;
    }

    P.surface = wl_compositor_create_surface(P.compositor);
    P.shell_surface = wl_shell_get_shell_surface(P.shell, P.surface);
    wl_shell_surface_add_listener(P.shell_surface, &shell_surface_listener, NULL);
    wl_shell_surface_set_title(P.shell_surface, "titan-render");
    wl_shell_surface_set_toplevel(P.shell_surface);
    if (!keep_alpha()) {
        /* Opaque page: tell the compositor, so it does not blend what is underneath. */
        struct wl_region *region = wl_compositor_create_region(P.compositor);
        wl_region_add(region, 0, 0, width, height);
        wl_surface_set_opaque_region(P.surface, region);
        wl_region_destroy(region);
    }

    P.window = wl_egl_window_create(P.surface, width, height);
    P.egl_surface = eglCreateWindowSurface(P.egl, config, (EGLNativeWindowType)P.window, NULL);
    if (P.egl_surface == EGL_NO_SURFACE) {
        fprintf(stderr, "[present] eglCreateWindowSurface failed (0x%x)\n", eglGetError());
        return -1;
    }
    if (!eglMakeCurrent(P.egl, P.egl_surface, P.egl_surface, P.context)) {
        fprintf(stderr, "[present] eglMakeCurrent failed (0x%x)\n", eglGetError());
        return -1;
    }
    /* No blocking swap: a hidden window gets no frame callbacks, and a swap that
     * waited for one would stall the main loop. */
    eglSwapInterval(P.egl, 0);

    P.image_target_texture =
        (void (*)(GLenum, GLeglImageOES))eglGetProcAddress("glEGLImageTargetTexture2DOES");
    if (!P.image_target_texture) {
        fprintf(stderr, "[present] GL_OES_EGL_image is missing\n");
        return -1;
    }
    if (setup_gl() != 0) return -1;
    printf("  [present] %dx%d window, GL renderer: %s\n", width, height,
           (const char *)glGetString(GL_RENDERER));
    return 0;
}

int present_image(void *egl_image) {
    if (!P.program) return -1;
    glBindTexture(GL_TEXTURE_2D, P.texture);
    P.image_target_texture(GL_TEXTURE_2D, (GLeglImageOES)egl_image);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    /* The callback only feeds the frame_presented count; nothing waits for it. */
    struct wl_callback *callback = wl_surface_frame(P.surface);
    wl_callback_add_listener(callback, &frame_listener, NULL);
    if (!eglSwapBuffers(P.egl, P.egl_surface)) {
        fprintf(stderr, "[present] eglSwapBuffers failed (0x%x)\n", eglGetError());
        wl_callback_destroy(callback);
        return -1;
    }

    if (P.frames == 0) {
        GLenum error = glGetError();
        if (error != GL_NO_ERROR) fprintf(stderr, "[present] GL error 0x%x on the first frame\n", error);
    }
    if (P.frames == 0) apply_order();
    P.frames++;
    return wl_display_flush(P.display) < 0 && wl_display_get_error(P.display) ? -1 : 0;
}

int present_fd(void) {
    return P.display ? wl_display_get_fd(P.display) : -1;
}

/* Mali reads the same connection from inside EGL calls, so events for this
 * file's objects can already be queued when the descriptor is not readable;
 * hence dispatch_pending on both sides of a non-blocking read. */
int present_dispatch(void) {
    if (!P.display) return -1;
    while (wl_display_prepare_read(P.display) != 0) {
        /* After a fatal error this returns -1 without emptying the queue; looping
         * on it would spin forever. */
        if (wl_display_dispatch_pending(P.display) < 0) return -1;
    }
    wl_display_flush(P.display);
    struct pollfd fd = { wl_display_get_fd(P.display), POLLIN, 0 };
    if (poll(&fd, 1, 0) > 0) {
        if (wl_display_read_events(P.display) < 0) return -1;
    } else {
        wl_display_cancel_read(P.display);
    }
    if (wl_display_dispatch_pending(P.display) < 0) return -1;
    return wl_display_get_error(P.display) ? -1 : 0;
}

/* present.h — puts the frames WPE exports on the TV's panel (see present.c).
 *
 * The prototypes use void pointers because titan-shell-render.c declares its
 * own opaque Wayland and EGL types instead of including the real headers. */

#ifndef PRESENT_H
#define PRESENT_H

/* Creates a width x height window on the compositor behind wl_display and a
 * GLES2 context on egl_display to draw into it. order is the firmware's
 * z-order for the window (the stock UI sits at 5); negative leaves the
 * window where the compositor puts it. frame_presented is called when the
 * compositor reports a frame as shown; it is for statistics only, nothing in
 * the frame path waits for it. Returns 0 on success. */
int present_init(void *wl_display, void *egl_display, int width, int height, int order,
                 void (*frame_presented)(void));

/* Draws one exported EGLImage, scaled to the window, and commits it.
 * Returns 0, or -1 when the frame could not be handed to the compositor. */
int present_image(void *egl_image);

/* The compositor connection's descriptor, and the function to call when it
 * is readable (and now and then regardless: Mali reads the same socket). */
int  present_fd(void);
/* Returns 0, or -1 once the compositor connection is dead. */
int  present_dispatch(void);

#endif /* PRESENT_H */

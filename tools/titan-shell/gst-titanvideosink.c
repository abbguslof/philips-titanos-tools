/*
 * titanvideosink: hole-punch video sink for the WPE runtime on the TPN256E TV.
 *
 * A bin around the TV's own video-plane sink (nvtvideosink by default).  WebKit, built with
 * the run-time hole-punch patch and started with WEBKIT_GST_HOLEPUNCH_SINK=titanvideosink,
 * creates one of these per <video> and tells it where the video is on the page through the
 * string property "rectangle" ("x,y,width,height", in view pixels), the same convention as
 * westerossink.  This element translates that into whatever the inner sink wants, so the
 * vendor specifics stay out of WebKit.
 *
 * The hardware decoder lives inside the bin, linked straight to the sink:
 *     [ghost sink pad: compressed video] -> omx_nvt_video_dec -> nvtvideosink
 * The TV's display driver rejects frames that reach the sink late relative to the decoder
 * ("frame index does not match" in the kernel log), which is what happens with the queue
 * playbin always puts in front of a video sink.  Because the bin's sink pad accepts
 * compressed video, playbin stops autoplugging at the demuxer/parser and its queue ends up
 * in front of the decoder, where it does no harm.
 *
 * Environment:
 *   TITAN_VIDEO_SINK_INNER   factory name of the inner sink (default "nvtvideosink")
 *   TITAN_VIDEO_DECODER      factory name of the decoder inside the bin (default
 *                            "omx_nvt_video_dec"); "none" = no decoder, the bin takes
 *                            whatever the inner sink takes
 *   TITAN_VIDEO_VIEW_SIZE    WxH of the web view the rectangles refer to (default 1920x1080)
 *   TITAN_VIDEO_PANEL_SIZE   WxH of the video plane's coordinate space (default 3840x2160:
 *                            the plane is addressed in panel pixels, whatever the UI size)
 *   TITAN_VIDEO_FIT          "contain" (default): keep the video's aspect ratio inside the
 *                            rectangle WebKit gives, centred, like CSS object-fit: contain;
 *                            "fill": stretch to the rectangle
 */
#include <gst/gst.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PACKAGE "titanvideosink"

GST_DEBUG_CATEGORY_STATIC(titan_video_sink_debug);
#define GST_CAT_DEFAULT titan_video_sink_debug

typedef struct {
    GstBin parent;
    GstElement *decoder;      /* NULL without a decoder inside the bin */
    GstPad *decoder_sink;     /* its sink pad, the ghost pad's target */
    GstElement *inner;
    gchar *rectangle;         /* last value set, as given */
    gint x, y, width, height; /* parsed, view pixels */
    gboolean have_rectangle;
    gint view_width, view_height;
    gint panel_width, panel_height;
    /* Display aspect ratio of the stream (width x pixel aspect : height), from the input
     * caps; 0 until known.  WebKit's rectangle is the element's box, not the fitted video. */
    gint aspect_width, aspect_height;
    gboolean fit_contain;
    /* What nvtvideosink's "rect-clip" pointer property points at: two rectangles of four
     * guint32 each.  Layout read from libgstnvtsink.so (reset_geometry_crop and the
     * rect-geometry getter); kept in the object because the property takes a pointer. */
    struct {
        guint32 x, y, width, height;                     /* destination, panel pixels */
        guint32 crop_x, crop_y, crop_width, crop_height; /* source, video pixels; all zero = whole frame */
    } nvt_rect;
    /* Serialises writers of nvt_rect and the property set that hands it over: the
     * rectangle comes from WebKit's thread and from the state-change thread. */
    GMutex nvt_lock;
} TitanVideoSink;

typedef struct {
    GstBinClass parent_class;
} TitanVideoSinkClass;

enum { PROP_0, PROP_RECTANGLE, PROP_STATS };

GType titan_video_sink_get_type(void);
G_DEFINE_TYPE(TitanVideoSink, titan_video_sink, GST_TYPE_BIN)

/* "WxH" with both between 16 and 8192; anything else leaves the defaults. */
static void size_from_env(const char *name, gint *width, gint *height) {
    const char *value = g_getenv(name);
    if (!value) return;
    gchar *end = NULL;
    gint64 w = g_ascii_strtoll(value, &end, 10);
    if (end == value || *end != 'x') return;
    const gchar *second = end + 1;
    gint64 h = g_ascii_strtoll(second, &end, 10);
    if (end == second || *end != '\0') return;
    if (w < 16 || w > 8192 || h < 16 || h > 8192) return;
    *width = (gint)w;
    *height = (gint)h;
}

/* "x,y,width,height": four decimal integers, each within +-65536, sizes not negative. */
static gboolean parse_rectangle(const gchar *text, gint *x, gint *y, gint *width, gint *height) {
    gint64 values[4];
    const gchar *cursor = text;
    if (!text) return FALSE;
    for (int i = 0; i < 4; i++) {
        gchar *end = NULL;
        values[i] = g_ascii_strtoll(cursor, &end, 10);
        if (end == cursor || values[i] < -65536 || values[i] > 65536) return FALSE;
        if (*end != (i < 3 ? ',' : '\0')) return FALSE;
        cursor = end + 1;
    }
    if (values[2] < 0 || values[3] < 0) return FALSE;
    *x = (gint)values[0];
    *y = (gint)values[1];
    *width = (gint)values[2];
    *height = (gint)values[3];
    return TRUE;
}

/* Hand the current rectangle to the inner sink.  Implemented per inner sink type in
 * titan_video_sink_apply_rectangle_nvt(); other sinks with a "rectangle" string property
 * simply get the string forwarded. */
static void titan_video_sink_apply_rectangle_nvt(TitanVideoSink *self, gint x, gint y, gint width, gint height);

static void titan_video_sink_apply_rectangle(TitanVideoSink *self) {
    if (!self->inner)
        return;
    GST_OBJECT_LOCK(self);
    gboolean have = self->have_rectangle;
    gint view_x = self->x, view_y = self->y, view_w = self->width, view_h = self->height;
    gint aspect_w = self->aspect_width, aspect_h = self->aspect_height;
    GST_OBJECT_UNLOCK(self);
    if (!have)
        return;

    /* Scale from view pixels to panel pixels. */
    gint x = (gint)((gint64)view_x * self->panel_width / self->view_width);
    gint y = (gint)((gint64)view_y * self->panel_height / self->view_height);
    gint width = (gint)((gint64)view_w * self->panel_width / self->view_width);
    gint height = (gint)((gint64)view_h * self->panel_height / self->view_height);

    /* Fit the video's aspect ratio into the box, centred (pillarbox or letterbox). */
    if (self->fit_contain && aspect_w > 0 && aspect_h > 0 && width > 0 && height > 0) {
        if ((gint64)width * aspect_h > (gint64)height * aspect_w) {
            gint fitted = (gint)((gint64)height * aspect_w / aspect_h) & ~1;
            x += (width - fitted) / 2;
            width = fitted;
        } else {
            gint fitted = (gint)((gint64)width * aspect_h / aspect_w) & ~1;
            y += (height - fitted) / 2;
            height = fitted;
        }
    }

    GObjectClass *inner_class = G_OBJECT_GET_CLASS(self->inner);
    GParamSpec *rectangle = g_object_class_find_property(inner_class, "rectangle");
    if (rectangle && G_PARAM_SPEC_VALUE_TYPE(rectangle) == G_TYPE_STRING) {
        gchar *value = g_strdup_printf("%d,%d,%d,%d", x, y, width, height);
        g_object_set(self->inner, "rectangle", value, NULL);
        g_free(value);
        return;
    }
    if (g_object_class_find_property(inner_class, "rect-clip")) {
        titan_video_sink_apply_rectangle_nvt(self, x, y, width, height);
        return;
    }
    GST_INFO_OBJECT(self, "inner sink has no rectangle control; video rectangle %d,%d %dx%d not applied", x, y, width, height);
}

static void titan_video_sink_apply_rectangle_nvt(TitanVideoSink *self, gint x, gint y, gint width, gint height) {
    /* Clamp to the panel: the values end up as DRM plane coordinates. */
    if (x < 0) { width += x; x = 0; }
    if (y < 0) { height += y; y = 0; }
    if (x + width > self->panel_width) width = self->panel_width - x;
    if (y + height > self->panel_height) height = self->panel_height - y;
    if (width <= 0 || height <= 0) {
        GST_INFO_OBJECT(self, "video rectangle is off the panel; left unchanged");
        return;
    }
    /* It is not known whether the sink copies the structure when the property is set or
     * keeps the pointer, so the storage lives in the object and is only ever replaced
     * by whole, valid rectangles (no zeroed intermediate state), one writer at a time. */
    g_mutex_lock(&self->nvt_lock);
    self->nvt_rect.x = (guint32)x;
    self->nvt_rect.y = (guint32)y;
    self->nvt_rect.width = (guint32)width;
    self->nvt_rect.height = (guint32)height;
    /* Before the sink has started it picks the rectangle up by itself; afterwards it has
     * to be told to push the stored rectangle to the video plane (rect-clip-trigger),
     * which is how the firmware's own player sets it: both properties in one call. */
    GstState state = GST_STATE_NULL;
    gst_element_get_state(self->inner, &state, NULL, 0);
    if (state >= GST_STATE_PAUSED && g_object_class_find_property(G_OBJECT_GET_CLASS(self->inner), "rect-clip-trigger"))
        g_object_set(self->inner, "rect-clip", (gpointer)&self->nvt_rect, "rect-clip-trigger", TRUE, NULL);
    else
        g_object_set(self->inner, "rect-clip", (gpointer)&self->nvt_rect, NULL);
    g_mutex_unlock(&self->nvt_lock);
    GST_INFO_OBJECT(self, "video plane window %d,%d %dx%d (sink state %s)", x, y, width, height, gst_element_state_get_name(state));
}

static void titan_video_sink_set_property(GObject *object, guint id, const GValue *value, GParamSpec *pspec) {
    TitanVideoSink *self = (TitanVideoSink *)object;
    switch (id) {
    case PROP_RECTANGLE: {
        const gchar *text = g_value_get_string(value);
        gint x, y, width, height;
        if (!parse_rectangle(text, &x, &y, &width, &height)) {
            GST_WARNING_OBJECT(self, "ignoring malformed rectangle '%s'", text ? text : "(null)");
            break;
        }
        GST_OBJECT_LOCK(self);
        gboolean changed = !self->have_rectangle || x != self->x || y != self->y || width != self->width || height != self->height;
        g_free(self->rectangle);
        self->rectangle = g_strdup(text);
        self->x = x;
        self->y = y;
        self->width = width;
        self->height = height;
        self->have_rectangle = TRUE;
        GST_OBJECT_UNLOCK(self);
        if (changed) {
            GST_INFO_OBJECT(self, "video rectangle %d,%d %dx%d", x, y, width, height);
            titan_video_sink_apply_rectangle(self);
        }
        break;
    }
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
    }
}

static void titan_video_sink_get_property(GObject *object, guint id, GValue *value, GParamSpec *pspec) {
    TitanVideoSink *self = (TitanVideoSink *)object;
    switch (id) {
    case PROP_RECTANGLE:
        GST_OBJECT_LOCK(self);
        g_value_set_string(value, self->rectangle);
        GST_OBJECT_UNLOCK(self);
        break;
    case PROP_STATS: {
        /* WebKit reads "rendered" and "dropped" from the video sink's statistics. */
        GstStructure *stats = NULL;
        GParamSpec *inner_stats = self->inner ? g_object_class_find_property(G_OBJECT_GET_CLASS(self->inner), "stats") : NULL;
        if (inner_stats && G_PARAM_SPEC_VALUE_TYPE(inner_stats) == GST_TYPE_STRUCTURE)
            g_object_get(self->inner, "stats", &stats, NULL);
        if (!stats)
            stats = gst_structure_new("application/x-gst-base-sink-stats", "rendered", G_TYPE_UINT64, (guint64)0,
                                      "dropped", G_TYPE_UINT64, (guint64)0, NULL);
        g_value_take_boxed(value, stats);
        break;
    }
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
    }
}

/* nvtvideosink starts with its video plane muted ("screen-mute", default TRUE) and only
 * unmutes when the application sets the property to FALSE: at once if a frame has been
 * shown, otherwise right after the first frame (gst_nvtvideosink_set_property, case 3).
 * Without this the pipeline runs cleanly and the screen stays black. */
static void titan_video_sink_unmute(TitanVideoSink *self) {
    if (!self->inner)
        return;
    GParamSpec *mute = g_object_class_find_property(G_OBJECT_GET_CLASS(self->inner), "screen-mute");
    if (mute && G_PARAM_SPEC_VALUE_TYPE(mute) == G_TYPE_BOOLEAN && (mute->flags & G_PARAM_WRITABLE)) {
        g_object_set(self->inner, "screen-mute", FALSE, NULL);
        GST_INFO_OBJECT(self, "asked the video plane sink to unmute");
    }
}

static GstStateChangeReturn titan_video_sink_change_state(GstElement *element, GstStateChange transition) {
    TitanVideoSink *self = (TitanVideoSink *)element;
    if (transition == GST_STATE_CHANGE_READY_TO_PAUSED)
        titan_video_sink_unmute(self);
    /* Give the inner sink the rectangle before it starts, which is when it reads it. */
    if (transition == GST_STATE_CHANGE_NULL_TO_READY || transition == GST_STATE_CHANGE_READY_TO_PAUSED)
        titan_video_sink_apply_rectangle(self);
    GstStateChangeReturn result = GST_ELEMENT_CLASS(titan_video_sink_parent_class)->change_state(element, transition);
    /* The firmware's own player re-applies the rectangle with rect-clip-trigger when the
     * sink reaches PAUSED; do the same, and once more when playback starts. */
    if (result != GST_STATE_CHANGE_FAILURE &&
        (transition == GST_STATE_CHANGE_READY_TO_PAUSED || transition == GST_STATE_CHANGE_PAUSED_TO_PLAYING))
        titan_video_sink_apply_rectangle(self);
    return result;
}

/* The vendor decoder names AV1 "video/av1"; GStreamer demuxers and parsers say
 * "video/x-av1".  The bin's sink pad speaks GStreamer's name and translates. */
#define VENDOR_AV1 "video/av1"
#define GST_AV1 "video/x-av1"

/* Caps the bin's sink pad accepts: the decoder's, plus GStreamer's name for AV1. */
static GstCaps *titan_video_sink_decoder_caps(TitanVideoSink *self) {
    GstCaps *caps = gst_caps_make_writable(gst_pad_query_caps(self->decoder_sink, NULL));
    if (gst_caps_is_any(caps) || gst_caps_is_empty(caps))
        return caps;
    guint count = gst_caps_get_size(caps);
    for (guint i = 0; i < count; i++) {
        GstStructure *structure = gst_caps_get_structure(caps, i);
        if (gst_structure_has_name(structure, VENDOR_AV1)) {
            GstStructure *copy = gst_structure_copy(structure);
            gst_structure_set_name(copy, GST_AV1);
            gst_caps_append_structure(caps, copy);
        }
    }
    return caps;
}

/* caps with "video/x-av1" renamed to the vendor's name; NULL if there is nothing to rename. */
static GstCaps *titan_video_sink_to_vendor_caps(GstCaps *caps) {
    GstCaps *result = NULL;
    for (guint i = 0; i < gst_caps_get_size(caps); i++) {
        if (!gst_structure_has_name(gst_caps_get_structure(caps, i), GST_AV1))
            continue;
        if (!result)
            result = gst_caps_copy(caps);
        gst_structure_set_name(gst_caps_get_structure(result, i), VENDOR_AV1);
    }
    return result;
}

static gboolean titan_video_sink_pad_query(GstPad *pad, GstObject *parent, GstQuery *query) {
    TitanVideoSink *self = (TitanVideoSink *)parent;
    if (!self->decoder_sink)
        return gst_pad_query_default(pad, parent, query);
    switch (GST_QUERY_TYPE(query)) {
    case GST_QUERY_CAPS: {
        GstCaps *filter = NULL;
        gst_query_parse_caps(query, &filter);
        GstCaps *caps = titan_video_sink_decoder_caps(self);
        if (filter) {
            GstCaps *filtered = gst_caps_intersect_full(filter, caps, GST_CAPS_INTERSECT_FIRST);
            gst_caps_unref(caps);
            caps = filtered;
        }
        gst_query_set_caps_result(query, caps);
        gst_caps_unref(caps);
        return TRUE;
    }
    case GST_QUERY_ACCEPT_CAPS: {
        GstCaps *caps = NULL;
        gst_query_parse_accept_caps(query, &caps);
        GstCaps *accepted = titan_video_sink_decoder_caps(self);
        gst_query_set_accept_caps_result(query, gst_caps_can_intersect(caps, accepted));
        gst_caps_unref(accepted);
        return TRUE;
    }
    default:
        return gst_pad_query_default(pad, parent, query);
    }
}

static gboolean titan_video_sink_pad_event(GstPad *pad, GstObject *parent, GstEvent *event) {
    TitanVideoSink *self = (TitanVideoSink *)parent;
    if (self->decoder_sink && GST_EVENT_TYPE(event) == GST_EVENT_CAPS) {
        GstCaps *caps = NULL;
        gst_event_parse_caps(event, &caps);
        GST_INFO_OBJECT(self, "input %" GST_PTR_FORMAT, caps);
        const GstStructure *structure = gst_caps_get_structure(caps, 0);
        gint video_width = 0, video_height = 0, par_n = 1, par_d = 1;
        gst_structure_get_int(structure, "width", &video_width);
        gst_structure_get_int(structure, "height", &video_height);
        if (!gst_structure_get_fraction(structure, "pixel-aspect-ratio", &par_n, &par_d) || par_n <= 0 || par_d <= 0)
            par_n = par_d = 1;
        if (video_width > 0 && video_height > 0 && video_width <= 16384 && video_height <= 16384 && par_n <= 4096 && par_d <= 4096) {
            GST_OBJECT_LOCK(self);
            self->aspect_width = video_width * par_n;
            self->aspect_height = video_height * par_d;
            GST_OBJECT_UNLOCK(self);
            GST_INFO_OBJECT(self, "video %dx%d, pixel aspect %d/%d", video_width, video_height, par_n, par_d);
            titan_video_sink_apply_rectangle(self);
        }
        GstCaps *vendor = titan_video_sink_to_vendor_caps(caps);
        if (vendor) {
            GstEvent *renamed = gst_event_new_caps(vendor);
            gst_event_set_seqnum(renamed, gst_event_get_seqnum(event));
            gst_caps_unref(vendor);
            gst_event_unref(event);
            event = renamed;
        }
    }
    return gst_pad_event_default(pad, parent, event);
}

static void titan_video_sink_finalize(GObject *object) {
    TitanVideoSink *self = (TitanVideoSink *)object;
    gst_clear_object(&self->decoder_sink);
    g_free(self->rectangle);
    g_mutex_clear(&self->nvt_lock);
    G_OBJECT_CLASS(titan_video_sink_parent_class)->finalize(object);
}

static void titan_video_sink_init(TitanVideoSink *self) {
    g_mutex_init(&self->nvt_lock);
    self->view_width = 1920;
    self->view_height = 1080;
    self->panel_width = 3840;
    self->panel_height = 2160;
    const char *fit = g_getenv("TITAN_VIDEO_FIT");
    self->fit_contain = !(fit && !strcmp(fit, "fill"));
    size_from_env("TITAN_VIDEO_VIEW_SIZE", &self->view_width, &self->view_height);
    size_from_env("TITAN_VIDEO_PANEL_SIZE", &self->panel_width, &self->panel_height);

    const char *inner_name = g_getenv("TITAN_VIDEO_SINK_INNER");
    if (!inner_name || !*inner_name)
        inner_name = "nvtvideosink";
    self->inner = gst_element_factory_make(inner_name, "titan-inner-video-sink");
    if (!self->inner) {
        GST_ERROR_OBJECT(self, "inner video sink '%s' is not available", inner_name);
        return;
    }
    gst_bin_add(GST_BIN(self), self->inner);

    const char *decoder_name = g_getenv("TITAN_VIDEO_DECODER");
    if (!decoder_name || !*decoder_name)
        decoder_name = "omx_nvt_video_dec";
    if (strcmp(decoder_name, "none") != 0) {
        self->decoder = gst_element_factory_make(decoder_name, "titan-video-decoder");
        if (!self->decoder)
            GST_ERROR_OBJECT(self, "decoder '%s' is not available; the bin takes decoded video only", decoder_name);
    }
    if (self->decoder) {
        gst_bin_add(GST_BIN(self), self->decoder);
        if (!gst_element_link(self->decoder, self->inner)) {
            GST_ERROR_OBJECT(self, "cannot link %s to %s; the bin takes decoded video only", decoder_name, inner_name);
            gst_bin_remove(GST_BIN(self), self->decoder);
            self->decoder = NULL;
        }
    }

    GstPad *target = gst_element_get_static_pad(self->decoder ? self->decoder : self->inner, "sink");
    if (target) {
        GstPad *ghost = gst_ghost_pad_new("sink", target);
        if (self->decoder) {
            self->decoder_sink = gst_object_ref(target);
            gst_pad_set_query_function(ghost, titan_video_sink_pad_query);
            gst_pad_set_event_function(ghost, titan_video_sink_pad_event);
        }
        gst_element_add_pad(GST_ELEMENT(self), ghost);
        gst_object_unref(target);
    }
    GST_OBJECT_FLAG_SET(self, GST_ELEMENT_FLAG_SINK);
}

static void titan_video_sink_class_init(TitanVideoSinkClass *klass) {
    GObjectClass *object_class = G_OBJECT_CLASS(klass);
    GstElementClass *element_class = GST_ELEMENT_CLASS(klass);
    object_class->set_property = titan_video_sink_set_property;
    object_class->get_property = titan_video_sink_get_property;
    object_class->finalize = titan_video_sink_finalize;
    element_class->change_state = titan_video_sink_change_state;

    g_object_class_install_property(object_class, PROP_RECTANGLE,
        g_param_spec_string("rectangle", "Rectangle", "Video window on the page as \"x,y,width,height\" in view pixels", NULL,
                            G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
    g_object_class_install_property(object_class, PROP_STATS,
        g_param_spec_boxed("stats", "Statistics", "Statistics of the inner sink", GST_TYPE_STRUCTURE,
                           G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));

    gst_element_class_set_static_metadata(element_class, "Titan hole-punch video sink", "Sink/Video",
        "Shows video on the TV's video plane behind the web page", "philips-titanos-tools");
}

static gboolean plugin_init(GstPlugin *plugin) {
    GST_DEBUG_CATEGORY_INIT(titan_video_sink_debug, "titanvideosink", 0, "Titan hole-punch video sink");
    return gst_element_register(plugin, "titanvideosink", GST_RANK_NONE, titan_video_sink_get_type());
}

GST_PLUGIN_DEFINE(GST_VERSION_MAJOR, GST_VERSION_MINOR, titanvideosink, "Titan hole-punch video sink", plugin_init, "0.1", "LGPL",
                  "titan-shell", "https://github.com/abbguslof/philips-titanos-tools")

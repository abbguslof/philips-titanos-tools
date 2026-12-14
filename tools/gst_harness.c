/*
 * Minimal GStreamer harness for the Philips Titan OS lab.
 *
 * The stock image ships GStreamer plugins and libgstreamer-1.0.so but no
 * gst-launch-1.0 / gst-inspect-1.0. This tool resolves the small GStreamer and
 * GObject ABI surface with dlsym so it can build without GStreamer headers or
 * a target sysroot.
 *
 * Build on the workstation:
 *   zig cc -target arm-linux-gnueabihf -O2 -Wall -Wextra -Werror \
 *     -o gst_harness tools/gst_harness.c -ldl
 * or:
 *   arm-linux-gnueabihf-gcc -O2 -Wall -Wextra -Werror \
 *     -o gst_harness tools/gst_harness.c -ldl
 *
 * Run on the TV with the stock GStreamer environment (see note 61):
 *   gst_harness list [filter]
 *   gst_harness props <element>
 *   [HARNESS_RECT_CLIP=x,y,w,h,cx,cy,cw,ch] \
 *     gst_harness run '<pipeline>' [seconds]
 *
 * HARNESS_RECT_CLIP sets the nvtvideosink "rect-clip" pointer property on the
 * element named "sink" and raises "rect-clip-trigger", then reads
 * "rect-geometry" back. MIT-licensed clean-room implementation.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef unsigned int guint;
typedef unsigned long GType;
typedef int GstStateChangeReturn;
typedef uint64_t GstClockTime;
typedef struct GList { void *data; struct GList *next; struct GList *prev; } GList;
typedef struct GError { guint domain; int code; char *message; } GError;

static void *libgst, *libgobj;
static void *sym(const char *name) {
    void *p = dlsym(libgst, name);
    if (!p && libgobj) p = dlsym(libgobj, name);
    if (!p) p = dlsym(RTLD_DEFAULT, name);
    if (!p) fprintf(stderr, "missing symbol: %s\n", name);
    return p;
}

int main(int argc, char **argv) {
    const char *libpath = getenv("GST_LIB_PATH");
    if (!libpath) libpath = "/mtd_apexe/board/lib/gstreamer/libgstreamer-1.0.so.0";
    libgobj = dlopen("libgobject-2.0.so.0", RTLD_NOW | RTLD_GLOBAL);
    libgst = dlopen(libpath, RTLD_NOW | RTLD_GLOBAL);
    if (!libgst) { fprintf(stderr, "dlopen %s: %s\n", libpath, dlerror()); return 1; }
    void (*gst_init)(int *, char ***) = (void (*)(int *, char ***))sym("gst_init");
    if (!gst_init) return 1;
    int g_argc = 0; char **g_argv = NULL;
    gst_init(&g_argc, &g_argv);

    void (*gst_version)(guint *, guint *, guint *, guint *) = (void (*)(guint *, guint *, guint *, guint *))sym("gst_version");
    if (gst_version) {
        guint ma=0, mi=0, mu=0, na=0; gst_version(&ma,&mi,&mu,&na);
        printf("gstreamer %u.%u.%u.%u\n", ma, mi, mu, na);
    }

    const char *mode = argc > 1 ? argv[1] : "list";
    if (strcmp(mode, "list") == 0) {
        void *(*gst_registry_get)(void) = (void *(*)(void))sym("gst_registry_get");
        GType (*gst_element_factory_get_type)(void) = (GType (*)(void))sym("gst_element_factory_get_type");
        GList *(*gst_registry_get_feature_list)(void *, GType) = (GList *(*)(void *, GType))sym("gst_registry_get_feature_list");
        char *(*gst_object_get_name)(void *) = (char *(*)(void *))sym("gst_object_get_name");
        const char *(*gst_element_factory_get_metadata)(void *, const char *) = (const char *(*)(void *, const char *))sym("gst_element_factory_get_metadata");
        void (*gst_plugin_feature_list_free)(GList *) = (void (*)(GList *))sym("gst_plugin_feature_list_free");
        void *reg = gst_registry_get();
        GList *list = gst_registry_get_feature_list(reg, gst_element_factory_get_type());
        const char *filter = argc > 2 ? argv[2] : NULL;
        for (GList *n = list; n; n = n->next) {
            char *name = gst_object_get_name(n->data);
            const char *klass = gst_element_factory_get_metadata(n->data, "klass");
            const char *longname = gst_element_factory_get_metadata(n->data, "long-name");
            if (!filter || (name && strstr(name, filter)) || (klass && strstr(klass, filter)) || (longname && strstr(longname, filter))) {
                printf("%-28s | %-28s | %s\n", name ? name : "?", klass ? klass : "?", longname ? longname : "?");
            }
        }
        if (list && gst_plugin_feature_list_free) gst_plugin_feature_list_free(list);
        return 0;
    }

    if (strcmp(mode, "props") == 0) {
        if (argc < 3) { fprintf(stderr, "usage: props <element>\n"); return 2; }
        void *(*gst_element_factory_find)(const char *) = (void *(*)(const char *))sym("gst_element_factory_find");
        GType (*gst_element_factory_get_element_type)(void *) = (GType (*)(void *))sym("gst_element_factory_get_element_type");
        void *(*g_type_class_ref)(GType) = (void *(*)(GType))sym("g_type_class_ref");
        void *(*g_object_class_list_properties)(void *, guint *) = (void *(*)(void *, guint *))sym("g_object_class_list_properties");
        const char *(*g_param_spec_get_name)(void *) = (const char *(*)(void *))sym("g_param_spec_get_name");
        void *factory = gst_element_factory_find(argv[2]);
        if (!factory) { fprintf(stderr, "factory not found: %s\n", argv[2]); return 1; }
        void *(*gst_plugin_feature_load)(void *) = (void *(*)(void *))sym("gst_plugin_feature_load");
        if (gst_plugin_feature_load) {
            void *loaded = gst_plugin_feature_load(factory);
            if (loaded) factory = loaded;
        }
        GType type = gst_element_factory_get_element_type(factory);
        fprintf(stderr, "element type=%lu\n", (unsigned long)type);
        void *klass = g_type_class_ref(type);
        guint n = 0;
        void **props = (void **)g_object_class_list_properties(klass, &n);
        void *(*g_param_spec_get_default_value)(void *) = (void *(*)(void *))sym("g_param_spec_get_default_value");
        const char *(*g_type_name)(GType) = (const char *(*)(GType))sym("g_type_name");
        for (guint i = 0; i < n; i++) {
            const char *tn = "?";
            if (g_param_spec_get_default_value && g_type_name) {
                void *dv = g_param_spec_get_default_value(props[i]);
                if (dv) tn = g_type_name(*(GType *)dv);
            }
            printf("%-32s %s\n", g_param_spec_get_name(props[i]), tn ? tn : "?");
        }
        free(props);
        return 0;
    }

    if (strcmp(mode, "run") == 0) {
        if (argc < 3) { fprintf(stderr, "usage: run <pipeline> [seconds]\n"); return 2; }
        int seconds = argc > 3 ? atoi(argv[3]) : 4;
        void *(*gst_parse_launch)(const char *, GError **) = (void *(*)(const char *, GError **))sym("gst_parse_launch");
        GstStateChangeReturn (*gst_element_set_state)(void *, int) = (GstStateChangeReturn (*)(void *, int))sym("gst_element_set_state");
        GstStateChangeReturn (*gst_element_get_state)(void *, int *, int *, GstClockTime) = (GstStateChangeReturn (*)(void *, int *, int *, GstClockTime))sym("gst_element_get_state");
        void (*gst_object_unref)(void *) = (void (*)(void *))sym("gst_object_unref");
        void (*g_error_free)(GError *) = (void (*)(GError *))sym("g_error_free");
        GError *err = NULL;
        void *pipeline = gst_parse_launch(argv[2], &err);
        if (!pipeline) {
            fprintf(stderr, "parse failed: %s\n", err && err->message ? err->message : "unknown");
            if (err && g_error_free) g_error_free(err);
            return 1;
        }
        if (err) { fprintf(stderr, "parse warning: %s\n", err->message ? err->message : "unknown"); if (g_error_free) g_error_free(err); }
        void *(*gst_bin_get_by_name)(void *, const char *) = (void *(*)(void *, const char *))sym("gst_bin_get_by_name");
        void (*g_object_set)(void *, const char *, ...) = (void (*)(void *, const char *, ...))sym("g_object_set");
        void (*g_object_get)(void *, const char *, ...) = (void (*)(void *, const char *, ...))sym("g_object_get");
        void *sink = NULL;
        const char *rect = getenv("HARNESS_RECT_CLIP");
        if (gst_bin_get_by_name) sink = gst_bin_get_by_name(pipeline, "sink");
        if (sink && rect && g_object_set) {
            int32_t rc[8] = {0};
            if (sscanf(rect, "%d,%d,%d,%d,%d,%d,%d,%d", &rc[0], &rc[1], &rc[2], &rc[3], &rc[4], &rc[5], &rc[6], &rc[7]) == 8) {
                g_object_set(sink, "rect-clip", rc, NULL);
                g_object_set(sink, "rect-clip-trigger", 1, NULL);
                if (g_object_get) {
                    void *rg = NULL; int wpm = -1, pm = -1;
                    g_object_get(sink, "rect-geometry", &rg, "will-set-pic-mode", &wpm, "pic-mode", &pm, NULL);
                    printf("readback geom=%p wpm=%d pic=%d\n", rg, wpm, pm); fflush(stdout);
                    if (rg) { int *gv = (int*)rg; printf("geom ints: %d %d %d %d %d %d %d %d\n", gv[0],gv[1],gv[2],gv[3],gv[4],gv[5],gv[6],gv[7]); fflush(stdout); }
                }
                printf("rect-clip set: %d,%d,%d,%d / %d,%d,%d,%d trigger=1\n", rc[0],rc[1],rc[2],rc[3],rc[4],rc[5],rc[6],rc[7]); fflush(stdout);
            }
        }
        GstStateChangeReturn sr = gst_element_set_state(pipeline, 4);
        printf("set_state PLAYING -> %d\n", sr); fflush(stdout);
        sleep(seconds);
        int state = 0, pending = 0;
        GstStateChangeReturn gr = gst_element_get_state(pipeline, &state, &pending, 2ULL * 1000000000ULL);
        printf("get_state -> ret=%d state=%d pending=%d\n", gr, state, pending); fflush(stdout);
        if (gst_bin_get_by_name && g_object_get) {
            void *dec = gst_bin_get_by_name(pipeline, "dec");
            if (dec) {
                guint decoded = 0, dropped = 0;
                g_object_get(dec, "decoded-frames", &decoded, "dropped-frames", &dropped, NULL);
                printf("decoder stats decoded=%u dropped=%u\n", decoded, dropped); fflush(stdout);
            }
        }
        gst_element_set_state(pipeline, 1);
        gst_object_unref(pipeline);
        return (sr == 0 || gr == 0 || state == 4 || state == 3) ? 0 : 1;
    }

    fprintf(stderr, "usage: %s list [filter] | props <element> | run <pipeline> [seconds]\n", argv[0]);
    return 2;
}

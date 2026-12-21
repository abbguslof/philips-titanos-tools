/* wpe-smoke — dlopen all WPE libs in graph order and verify the full
 * library graph resolves under TV's glibc 2.36. Smoke test for M3.1+.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <dlfcn.h>

static void probe(const char *name) {
    void *h = dlopen(name, RTLD_NOW | RTLD_GLOBAL);
    if (h) {
        printf("  OK  %s @ %p\n", name, h);
    } else {
        printf("  FAIL %s : %s\n", name, dlerror());
    }
}

/* Minimal typedefs — just to resolve a couple of real functions and prove
 * calling into libwpe works. We don't construct a real WebView here. */
typedef const char *(*wpe_loader_get_loaded_implementation_library_name_fn)(void);
typedef int (*wpe_loader_init_fn)(const char *impl_library_name);

int main(int argc, char **argv) {
    const char *libdir = argc > 1 ? argv[1] : "/mtd_rwarea/apdat/titan-shell/usr/lib";
    printf("=== wpe-smoke: dlopen graph @ %s ===\n\n", libdir);

    /* Preload core deps first with RTLD_GLOBAL so transitive lookups succeed */
    probe("libdl.so.2");
    probe("libpthread.so.0");
    probe("libglib-2.0.so.0");
    probe("libgobject-2.0.so.0");
    probe("libgio-2.0.so.0");
    probe("libsoup-2.4.so.1");
    probe("libcairo.so.2");
    probe("libfreetype.so.6");
    probe("libharfbuzz.so.0");
    probe("libfontconfig.so.1");
    probe("libicui18n.so.70");
    probe("libicuuc.so.70");
    probe("libicudata.so.70");
    probe("libxml2.so.2");
    probe("libxslt.so.1");
    probe("libz.so.1");
    probe("libjpeg.so.9");
    probe("libpng16.so.16");
    probe("libwebp.so.7");
    probe("libgcrypt.so.20");
    probe("libgpg-error.so.0");
    probe("libtasn1.so.6");
    probe("libepoxy.so.0");
    probe("libdrm.so.2");
    probe("libgbm.so.1");
    probe("libwayland-server.so.0");
    probe("libwayland-client.so.0");
    probe("libxkbcommon.so.0");
    printf("\n");

    /* WPE stack */
    void *libwpe = dlopen("libwpe-1.0.so.1", RTLD_NOW | RTLD_GLOBAL);
    printf("  WPE  libwpe-1.0.so.1          @ %p\n", libwpe);
    if (!libwpe) printf("       error: %s\n", dlerror());

    void *libfdo = dlopen("libWPEBackend-fdo-1.0.so.1", RTLD_NOW | RTLD_GLOBAL);
    printf("  WPE  libWPEBackend-fdo-1.0.so @ %p\n", libfdo);
    if (!libfdo) printf("       error: %s\n", dlerror());

    void *libwk = dlopen("libWPEWebKit-1.0.so.3", RTLD_NOW | RTLD_GLOBAL);
    printf("  WPE  libWPEWebKit-1.0.so.3    @ %p\n", libwk);
    if (!libwk) printf("       error: %s\n", dlerror());
    printf("\n");

    if (libwpe) {
        wpe_loader_get_loaded_implementation_library_name_fn getimpl =
            dlsym(libwpe, "wpe_loader_get_loaded_implementation_library_name");
        if (getimpl) {
            const char *impl = getimpl();
            printf("  wpe_loader impl = %s\n", impl ? impl : "(null)");
        } else {
            printf("  no wpe_loader_get_loaded_implementation_library_name\n");
        }

        wpe_loader_init_fn init = dlsym(libwpe, "wpe_loader_init");
        if (init) {
            int r = init("libWPEBackend-fdo-1.0.so.1");
            printf("  wpe_loader_init(libWPEBackend-fdo-1.0.so.1) = %d\n", r);
        }
    }

    printf("\n[done]\n");
    return 0;
}

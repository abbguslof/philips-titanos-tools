/* https_post.cpp — blocking HTTPS POST through the TV's own libcurl.
 *
 * The WPE build this shim ships with has no TLS backend, and the firmware
 * has no curl headers to build against, so libcurl is loaded at run time and
 * driven through its ABI-stable easy interface.
 */

#include "https_post.h"

#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <mutex>

namespace {

struct CurlApi {
    int         (*global_init)(long);
    void*       (*easy_init)(void);
    int         (*easy_setopt)(void*, int, ...);
    int         (*easy_perform)(void*);
    int         (*easy_getinfo)(void*, int, ...);
    void        (*easy_cleanup)(void*);
    const char* (*easy_strerror)(int);
    void*       (*slist_append)(void*, const char*);
    void        (*slist_free_all)(void*);
};

/* Numeric values of the CURLOPT_/CURLINFO_ constants in curl's public header. */
enum {
    kOptWriteData      = 10001,
    kOptUrl            = 10002,
    kOptErrorBuffer    = 10010,
    kOptPostFields     = 10015,
    kOptUserAgent      = 10018,
    kOptHttpHeader     = 10023,
    kOptCaInfo         = 10065,
    kOptWriteFunction  = 20011,
    kOptTimeout        = 13,
    kOptPost           = 47,
    kOptPostFieldSize  = 60,
    kOptSslVerifyPeer  = 64,
    kOptConnectTimeout = 78,
    kOptSslVerifyHost  = 81,
    kOptNoSignal       = 99,
    kOptProtocols      = 181,
    kInfoResponseCode  = 0x200002,
    kProtoHttps        = 2,
    kGlobalDefault     = 3,
    kErrorBufferSize   = 256,
};

const size_t kMaxBody = 256 * 1024;

/* The caller blocks for the whole request. */
const long kConnectTimeoutSeconds = 8;
const long kTotalTimeoutSeconds   = 15;

size_t on_body(char* data, size_t size, size_t count, void* user) {
    auto* body = static_cast<std::string*>(user);
    size_t len = size * count;
    if (body->size() + len > kMaxBody) return 0;  /* short count aborts the transfer */
    body->append(data, len);
    return len;
}

const CurlApi* load_curl(std::string* error) {
    static std::once_flag once;
    static CurlApi        api{};
    static bool           ok = false;
    static std::string    load_error;

    std::call_once(once, [] {
        /* The WebProcess LD_LIBRARY_PATH mixes several vendor library sets.
         * Loading libcurl's dependencies by path first pins the combination
         * the firmware's own processes run with. */
        const char* preload = getenv("THUNDER_CURL_PRELOAD");
        if (!preload)
            preload = "/mtd_apexe/board/lib/libs/libcares.so.2:"
                      "/mtd_apexe/board/lib/libcrypto.so.3:"
                      "/mtd_apexe/board/lib/libssl.so.3";
        std::string list(preload);
        size_t start = 0;
        while (start <= list.size()) {
            size_t end = list.find(':', start);
            if (end == std::string::npos) end = list.size();
            if (end > start)
                (void)::dlopen(list.substr(start, end - start).c_str(), RTLD_NOW | RTLD_LOCAL);
            start = end + 1;
        }

        const char* path = getenv("THUNDER_CURL_PATH");
        if (!path || !*path) path = "/mtd_apexe/board/lib/libcurl.so.4";
        void* h = ::dlopen(path, RTLD_NOW | RTLD_LOCAL);
        if (!h) {
            const char* e = ::dlerror();
            load_error = std::string("dlopen libcurl: ") + (e ? e : "?");
            return;
        }

#define LOAD_SYM(field, name)                                                  \
        api.field = reinterpret_cast<decltype(api.field)>(::dlsym(h, name));    \
        if (!api.field) { load_error = "libcurl lacks " name; return; }
        LOAD_SYM(global_init,    "curl_global_init")
        LOAD_SYM(easy_init,      "curl_easy_init")
        LOAD_SYM(easy_setopt,    "curl_easy_setopt")
        LOAD_SYM(easy_perform,   "curl_easy_perform")
        LOAD_SYM(easy_getinfo,   "curl_easy_getinfo")
        LOAD_SYM(easy_cleanup,   "curl_easy_cleanup")
        LOAD_SYM(easy_strerror,  "curl_easy_strerror")
        LOAD_SYM(slist_append,   "curl_slist_append")
        LOAD_SYM(slist_free_all, "curl_slist_free_all")
#undef LOAD_SYM
        if (api.global_init(kGlobalDefault) != 0) {
            load_error = "curl_global_init failed";
            return;
        }
        ok = true;
    });

    if (!ok && error) *error = load_error;
    return ok ? &api : nullptr;
}

} /* anonymous namespace */

bool https_post(const std::string& url, const std::string& body,
                const char* content_type, HttpsResult* out) {
    *out = HttpsResult();
    if (url.compare(0, 8, "https://") != 0) {
        out->error = "refusing non-https URL";
        return false;
    }
    const CurlApi* c = load_curl(&out->error);
    if (!c) return false;

    void* h = c->easy_init();
    if (!h) {
        out->error = "curl_easy_init failed";
        return false;
    }

    /* The firmware's bundle on its read-only partition; the copy under
     * /etc/ssl is older and sits in a world-writable directory. */
    const char* ca = getenv("THUNDER_CA_BUNDLE");
    if (!ca || !*ca) ca = "/mtd_apexe/board/bin/cacert.pem";

    char        errbuf[kErrorBufferSize] = "";
    std::string type_header = std::string("Content-Type: ") + content_type;
    void*       headers = c->slist_append(nullptr, type_header.c_str());

    /* Every option matters for where the request goes or how the peer is
     * verified, so one rejected option fails the request. */
    int rejected = 0;
    rejected |= c->easy_setopt(h, kOptUrl, url.c_str());
    rejected |= c->easy_setopt(h, kOptProtocols, static_cast<long>(kProtoHttps));
    rejected |= c->easy_setopt(h, kOptPost, 1L);
    rejected |= c->easy_setopt(h, kOptPostFields, body.data());
    rejected |= c->easy_setopt(h, kOptPostFieldSize, static_cast<long>(body.size()));
    rejected |= c->easy_setopt(h, kOptHttpHeader, headers);
    rejected |= c->easy_setopt(h, kOptUserAgent, "Widevine CDM v1.0");
    rejected |= c->easy_setopt(h, kOptCaInfo, ca);
    rejected |= c->easy_setopt(h, kOptSslVerifyPeer, 1L);
    rejected |= c->easy_setopt(h, kOptSslVerifyHost, 2L);
    rejected |= c->easy_setopt(h, kOptConnectTimeout, kConnectTimeoutSeconds);
    rejected |= c->easy_setopt(h, kOptTimeout, kTotalTimeoutSeconds);
    rejected |= c->easy_setopt(h, kOptNoSignal, 1L);
    rejected |= c->easy_setopt(h, kOptErrorBuffer, errbuf);
    rejected |= c->easy_setopt(h, kOptWriteFunction, on_body);
    rejected |= c->easy_setopt(h, kOptWriteData, &out->body);

    int rc = -1;
    if (rejected) {
        out->error = "libcurl rejected a request option";
    } else {
        rc = c->easy_perform(h);
        if (rc == 0)
            c->easy_getinfo(h, kInfoResponseCode, &out->status);
        else
            out->error = errbuf[0] ? errbuf : c->easy_strerror(rc);
    }

    c->slist_free_all(headers);
    c->easy_cleanup(h);
    return rc == 0;
}

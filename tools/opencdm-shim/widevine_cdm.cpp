/* widevine_cdm.cpp — thin C wrapper around the stock Widevine CE CDM 16.3/16.4
 * on TPN256E, reusing the ABI layout M1 proved in m1-cdm-harness-p6.c.
 *
 * Exposed to the Thunder shim (libThunder.cpp) via four functions:
 *   wv_global_init(uuid_hex, storage_dir)   — load libs, set UUID, initialize+create
 *   wv_create_session(out_sid, buf, cap, sessionType)  — vtable slot 18
 *   wv_generate_request(sid, initDataType, pssh, len)  — vtable slot 19
 *   wv_global_shutdown()                     — destroy the CDM object
 *
 * Message events (license challenge etc.) are reported through a pure-C
 * callback that the shim registers before create().
 *
 * ABI layouts are hand-rolled Itanium C++ RTTI/vtables because the Widevine
 * CE CDM headers aren't shipped with the firmware and M1 proved that going
 * through real libstdc++ virtual classes is fragile across the 16.3/16.4
 * boundary. The layouts here are a 1:1 port of m1-cdm-harness-p6.c.
 */

#include "widevine_cdm.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <mutex>
#include <string>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

/* ------------------------------------------------- libstdc++ std::string clone */

typedef struct {
    char*    dataplus;
    uint32_t length;
    char     local[16];
} stdstr_t;

static void mkstr(stdstr_t* s, const char* c) {
    size_t n = c ? std::strlen(c) : 0;
    std::memset(s, 0, sizeof *s);
    if (n <= 15) {
        s->dataplus = s->local;
        s->length = static_cast<uint32_t>(n);
        if (n) std::memcpy(s->local, c, n);
    } else {
        char* buf = static_cast<char*>(std::malloc(n + 1));
        std::memcpy(buf, c, n);
        buf[n] = 0;
        s->dataplus = buf;
        s->length   = static_cast<uint32_t>(n);
        /* libstdc++ stores CAPACITY excluding the NUL in the heap-mode union. */
        *reinterpret_cast<uint32_t*>(s->local) = static_cast<uint32_t>(n);
    }
}
static void mkempty(stdstr_t* s) {
    std::memset(s, 0, sizeof *s);
    s->dataplus = s->local;
    s->length = 0;
}
static void mkbytes(stdstr_t* s, const uint8_t* b, size_t n) {
    std::memset(s, 0, sizeof *s);
    if (n <= 15) {
        s->dataplus = s->local;
        s->length = static_cast<uint32_t>(n);
        if (n) std::memcpy(s->local, b, n);
    } else {
        char* buf = static_cast<char*>(std::malloc(n + 1));
        std::memcpy(buf, b, n);
        buf[n] = 0;
        s->dataplus = buf;
        s->length   = static_cast<uint32_t>(n);
        *reinterpret_cast<uint32_t*>(s->local) = static_cast<uint32_t>(n);
    }
}

/* ---------------------------------------------- file-backed IStorage vtable */

static std::string g_store_dir;

/* bool-returning members follow cdm.h: true on success, false on failure.
 * M1 p6 had these inverted but the dtor-at-top vtable bug hid it. With the
 * vtable correct, the CDM now actually sees these returns. */
static bool stg_read(void* /*self*/, const stdstr_t* name, stdstr_t* out) {
    mkempty(out);  /* always leave out in a valid state */
    char path[512];
    std::snprintf(path, sizeof(path), "%s/%.*s", g_store_dir.c_str(),
                  (int)name->length, name->dataplus);
    FILE* f = std::fopen(path, "rb");
    std::fprintf(stderr, "[wv-stg] read(\"%.*s\") -> %s\n",
                 (int)name->length, name->dataplus, f ? "FOUND" : "ENOENT");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    long n = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (n <= 15) {
        if (n) (void)std::fread(out->local, 1, n, f);
        out->length = static_cast<uint32_t>(n);
    } else {
        char* buf = static_cast<char*>(std::malloc(n + 1));
        (void)std::fread(buf, 1, n, f);
        buf[n] = 0;
        out->dataplus = buf;
        out->length = static_cast<uint32_t>(n);
        *reinterpret_cast<uint32_t*>(out->local) = static_cast<uint32_t>(n);
    }
    std::fclose(f);
    return true;
}
static bool stg_write(void* /*self*/, const stdstr_t* name, const stdstr_t* data) {
    char path[512];
    std::snprintf(path, sizeof(path), "%s/%.*s", g_store_dir.c_str(),
                  (int)name->length, name->dataplus);
    ::mkdir(g_store_dir.c_str(), 0755);
    FILE* f = std::fopen(path, "wb");
    std::fprintf(stderr, "[wv-stg] write(\"%.*s\", %u B) -> %s\n",
                 (int)name->length, name->dataplus, data->length, f ? "OK" : "FAIL");
    if (!f) return false;
    size_t w = std::fwrite(data->dataplus, 1, data->length, f);
    std::fclose(f);
    return w == data->length;
}
static bool stg_exists(void* /*self*/, const stdstr_t* name) {
    char path[512];
    std::snprintf(path, sizeof(path), "%s/%.*s", g_store_dir.c_str(),
                  (int)name->length, name->dataplus);
    return ::access(path, F_OK) == 0;
}
static bool stg_rm(void* /*self*/, const stdstr_t* name) {
    char path[512];
    std::snprintf(path, sizeof(path), "%s/%.*s", g_store_dir.c_str(),
                  (int)name->length, name->dataplus);
    return ::unlink(path) == 0;
}
static int32_t stg_sz(void* /*self*/, const stdstr_t* name) {
    char path[512];
    std::snprintf(path, sizeof(path), "%s/%.*s", g_store_dir.c_str(),
                  (int)name->length, name->dataplus);
    struct stat st;
    return (::stat(path, &st) == 0) ? static_cast<int32_t>(st.st_size) : -1;
}
static int stg_list(void* /*self*/, void* /*out*/) { return 0; /* false: list not supported */ }
static void nop_dtor(void* /*self*/) { }

/* Itanium C++ ABI: virtual methods appear in declaration order. cdm.h
 * declares the destructor LAST on every interface, so D1/D0 sit at the END
 * of the vtable, not right after to/ti. The previous "{to, ti, d1, d0,
 * methods...}" layout (also in M1) shifted every call by two slots: the CDM
 * invoked nop_dtor when it meant now(), etc., and happened to not crash
 * because the dtors are no-ops. Real cause of the OpenSession SIGSEGV was
 * BUG 1 (dangling callback objects) but this layout had to be fixed too. */
typedef struct {
    void* to;   void* ti;
    void* read; void* write; void* exists; void* remove; void* size; void* list;
    void* d1;   void* d0;
} IStorage_vt;
static IStorage_vt stg_vt = {
    nullptr, nullptr,
    reinterpret_cast<void*>(stg_read),  reinterpret_cast<void*>(stg_write),
    reinterpret_cast<void*>(stg_exists),reinterpret_cast<void*>(stg_rm),
    reinterpret_cast<void*>(stg_sz),    reinterpret_cast<void*>(stg_list),
    reinterpret_cast<void*>(nop_dtor),  reinterpret_cast<void*>(nop_dtor)
};

/* ------------------------------------------------- IClock + ITimer vtables */

#include <ctime>
static int64_t clk_now(void* /*self*/) {
    struct timespec ts;
    if (::clock_gettime(CLOCK_REALTIME, &ts) == 0)
        return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
    return 0;
}
typedef struct {
    void* to; void* ti;
    void* now;
    void* d1; void* d0;
} IClock_vt;
static IClock_vt clk_vt = {
    nullptr, nullptr,
    reinterpret_cast<void*>(clk_now),
    reinterpret_cast<void*>(nop_dtor), reinterpret_cast<void*>(nop_dtor)
};

static void tmr_set(void* /*self*/, int64_t /*ms*/, void* /*cb*/, void* /*arg*/) { }
static void tmr_cancel(void* /*self*/, void* /*cb*/) { }
typedef struct {
    void* to; void* ti;
    void* set; void* cancel;
    void* d1; void* d0;
} ITimer_vt;
static ITimer_vt tmr_vt = {
    nullptr, nullptr,
    reinterpret_cast<void*>(tmr_set),  reinterpret_cast<void*>(tmr_cancel),
    reinterpret_cast<void*>(nop_dtor), reinterpret_cast<void*>(nop_dtor)
};

/* ------------------------------------------------------ IEventListener vtable */

static wv_on_message_cb  g_cb_message        = nullptr;
static wv_on_keys_change_cb g_cb_keys_change = nullptr;
static void*             g_cb_user          = nullptr;

static void evt_onMessage(void* /*self*/, const stdstr_t* sid, int msg_type,
                          const stdstr_t* msg) {
    if (g_cb_message) {
        g_cb_message(g_cb_user,
                     sid ? sid->dataplus : nullptr,
                     sid ? sid->length   : 0,
                     msg_type,
                     msg ? reinterpret_cast<const uint8_t*>(msg->dataplus) : nullptr,
                     msg ? msg->length   : 0);
    }
}
static void evt_onKSC(void* /*self*/, const stdstr_t* sid, int has_new) {
    if (g_cb_keys_change) {
        g_cb_keys_change(g_cb_user,
                         sid ? sid->dataplus : nullptr,
                         sid ? sid->length   : 0,
                         has_new);
    }
}
static void evt_onRC(void* /*self*/, const stdstr_t* /*sid*/) { }
typedef struct {
    void* to; void* ti;
    void* onMsg; void* onKSC; void* onRC;
    void* d1; void* d0;
} IEvent_vt;
static IEvent_vt evt_vt = {
    nullptr, nullptr,
    reinterpret_cast<void*>(evt_onMessage),
    reinterpret_cast<void*>(evt_onKSC),
    reinterpret_cast<void*>(evt_onRC),
    reinterpret_cast<void*>(nop_dtor), reinterpret_cast<void*>(nop_dtor)
};

/* ------------------------------------------------------- CDM object + bind */

typedef void* (*create_fn)(void* /*IEventListener*/, void* /*IStorage*/, int /*privacy*/);
typedef int   (*init_fn)(int /*SecureOutputType*/, const void* /*ClientInfo*/,
                         void* /*IStorage*/, void* /*IClock*/, void* /*ITimer*/,
                         int /*LogLevel*/);
typedef const char* (*version_fn)(void);
typedef void (*set_uuid_fn)(const void* /*16-byte uuid*/);

typedef struct { void* vptr; } Obj;

static std::mutex  g_mtx;
static bool        g_loaded = false;
static void*       g_hw     = nullptr;   /* libwvsrvapi */
static void*       g_hc     = nullptr;   /* libwidevine_ce_cdm_shared */
static void*       g_cdm    = nullptr;   /* Cdm* */

static bool parse_uuid_hex(const char* hex, uint8_t out[16]) {
    uint8_t b = 0; int n = 0; int bytes = 0;
    for (const char* p = hex; *p; ++p) {
        if (*p == '-') continue;
        char c = *p;
        int v = (c >= '0' && c <= '9') ? c - '0'
              : (c >= 'a' && c <= 'f') ? c - 'a' + 10
              : (c >= 'A' && c <= 'F') ? c - 'A' + 10 : -1;
        if (v < 0) return false;
        b = static_cast<uint8_t>((b << 4) | v);
        if (++n == 2) {
            if (bytes == 16) return false;
            out[bytes++] = b;
            b = 0;
            n = 0;
        }
    }
    return bytes == 16;
}

extern "C" int wv_global_init(const char* wvsrv_path,
                              const char* cdm_path,
                              const char* uuid_hex,
                              const char* storage_dir,
                              wv_on_message_cb on_msg,
                              wv_on_keys_change_cb on_ksc,
                              void* user) {
    std::lock_guard<std::mutex> lk(g_mtx);
    if (g_loaded) return 0;
    if (!wvsrv_path)     wvsrv_path = "libwvsrvapi.so";
    if (!cdm_path)       cdm_path   = "libwidevine_ce_cdm_shared.so";
    if (!uuid_hex || !*uuid_hex)
        uuid_hex = "983e58f1f5ffac4789a1d73fb968f740";  /* nvtsvppr40 */
    /* Persistent default; /tmp wipes on reboot and forces re-provisioning. */
    if (!storage_dir || !*storage_dir)
        storage_dir = "/mtd_rwarea/thunder-widevine-store";

    g_store_dir = storage_dir;
    ::mkdir(g_store_dir.c_str(), 0755);
    g_cb_message     = on_msg;
    g_cb_keys_change = on_ksc;
    g_cb_user        = user;

    g_hw = ::dlopen(wvsrv_path, RTLD_NOW | RTLD_GLOBAL);
    if (!g_hw) { std::fprintf(stderr, "[wv] dlopen(%s): %s\n", wvsrv_path, ::dlerror()); return 1; }
    g_hc = ::dlopen(cdm_path, RTLD_NOW | RTLD_GLOBAL);
    if (!g_hc) { std::fprintf(stderr, "[wv] dlopen(%s): %s\n", cdm_path, ::dlerror()); return 2; }

    version_fn  ver      = reinterpret_cast<version_fn>(::dlsym(g_hc,
        "_ZN8widevine3Cdm7versionEv"));
    set_uuid_fn set_uuid = reinterpret_cast<set_uuid_fn>(::dlsym(g_hw,
        "WV_Platform_SetUUID"));
    init_fn     init     = reinterpret_cast<init_fn>(::dlsym(g_hc,
        "_ZN8widevine3Cdm10initializeENS0_16SecureOutputTypeERKNS0_10ClientInfoEPNS0_8IStorageEPNS0_6IClockEPNS0_6ITimerENS0_8LogLevelE"));
    create_fn   create   = reinterpret_cast<create_fn>(::dlsym(g_hc,
        "_ZN8widevine3Cdm6createEPNS0_14IEventListenerEPNS0_8IStorageEb"));
    if (!ver || !init || !create) {
        std::fprintf(stderr, "[wv] missing symbol version=%p init=%p create=%p\n",
                     (void*)ver, (void*)init, (void*)create);
        return 3;
    }
    std::fprintf(stderr, "[wv] version = %s\n", ver());

    /* BUG-1 FIX: Cdm::initialize/create store these pointers process-wide
     * (storage+clock+timer in a static engine, listener+storage in the Cdm).
     * If we put them on the stack they're freed when wv_global_init returns,
     * and OpenSession later dereferences garbage vtables (that's the SIGSEGV
     * we hit in the previous build). Must live for the lifetime of the CDM. */
    static stdstr_t ci[6];
    static bool     ci_ready = false;
    if (!ci_ready) {
        mkstr(&ci[0], "libThunder-shim");
        mkstr(&ci[1], "0.1");
        mkstr(&ci[2], "TPN256E");
        mkstr(&ci[3], "TPN256E");
        mkstr(&ci[4], "armhf");
        mkstr(&ci[5], "m4");
        ci_ready = true;
    }

    static Obj stg_obj = { reinterpret_cast<char*>(&stg_vt) + 8 };
    static Obj clk_obj = { reinterpret_cast<char*>(&clk_vt) + 8 };
    static Obj tmr_obj = { reinterpret_cast<char*>(&tmr_vt) + 8 };
    static Obj evt_obj = { reinterpret_cast<char*>(&evt_vt) + 8 };

    /* Call order matches M1 p6 exactly: init -> SetUUID -> create.
     * SecureOutputType=0 (kOpaqueHandle) is what M1 proved. */
    int st = init(/*kOpaqueHandle*/ 0, &ci[0], &stg_obj, &clk_obj, &tmr_obj,
                  /*LogLevel=*/ 4 /*kVerbose*/);
    std::fprintf(stderr, "[wv] Cdm::initialize = %d\n", st);
    if (st != 0 && st != 101 /* kNeedsDeviceCertificate */) return 10 + st;

    if (set_uuid) {
        uint8_t uuid[16];
        if (!parse_uuid_hex(uuid_hex, uuid)) {
            std::fprintf(stderr, "[wv] bad uuid hex %s\n", uuid_hex);
            return 4;
        }
        set_uuid(uuid);
        std::fprintf(stderr, "[wv] WV_Platform_SetUUID(%s) ok\n", uuid_hex);
    } else {
        std::fprintf(stderr, "[wv] WV_Platform_SetUUID symbol missing — using default\n");
    }

    g_cdm = create(&evt_obj, &stg_obj, 0 /*privacy_mode*/);
    std::fprintf(stderr, "[wv] Cdm::create = %p\n", g_cdm);
    if (!g_cdm) return 20;

    g_loaded = true;
    return 0;
}

extern "C" int wv_create_session(char* out_sid, uint32_t out_cap, uint32_t* out_len,
                                 int session_type /*0=Temporary 1=PersistentUsage 2=PersistentLicense*/) {
    std::lock_guard<std::mutex> lk(g_mtx);
    if (!g_cdm) return -1;
    void** vt = *static_cast<void***>(g_cdm);
    typedef int (*cs_fn)(void*, int, stdstr_t*);
    cs_fn createSession = reinterpret_cast<cs_fn>(vt[18]);

    stdstr_t sid;
    mkempty(&sid);
    int rc = createSession(g_cdm, session_type, &sid);
    if (rc != 0) return rc;

    uint32_t copy = sid.length < out_cap ? sid.length : (out_cap ? out_cap - 1 : 0);
    if (out_sid && out_cap) {
        std::memcpy(out_sid, sid.dataplus, copy);
        out_sid[copy] = 0;
    }
    if (out_len) *out_len = sid.length;
    if (sid.dataplus != sid.local) std::free(sid.dataplus);
    return 0;
}

extern "C" bool wv_is_provisioned() {
    std::lock_guard<std::mutex> lk(g_mtx);
    if (!g_cdm) return false;
    void** vt = *static_cast<void***>(g_cdm);
    typedef bool (*fn_t)(void*);
    fn_t fn = reinterpret_cast<fn_t>(vt[9]);
    bool rc = fn(g_cdm);
    std::fprintf(stderr, "[wv] Cdm::isProvisioned = %d\n", (int)rc);
    return rc;
}

extern "C" int wv_get_provisioning_request(uint8_t* buf, uint32_t cap, uint32_t* out_len) {
    std::lock_guard<std::mutex> lk(g_mtx);
    if (!g_cdm) return -1;
    void** vt = *static_cast<void***>(g_cdm);
    typedef int (*fn_t)(void*, stdstr_t*);
    fn_t fn = reinterpret_cast<fn_t>(vt[10]);
    stdstr_t req;
    mkempty(&req);
    int rc = fn(g_cdm, &req);
    std::fprintf(stderr, "[wv] Cdm::getProvisioningRequest = %d len=%u\n", rc, req.length);
    if (rc == 0) {
        uint32_t copy = req.length < cap ? req.length : cap;
        if (buf && cap) std::memcpy(buf, req.dataplus, copy);
        if (out_len) *out_len = req.length;
    }
    if (req.dataplus != req.local) std::free(req.dataplus);
    return rc;
}

extern "C" int wv_handle_provisioning_response(const uint8_t* resp, uint32_t resp_len) {
    std::lock_guard<std::mutex> lk(g_mtx);
    if (!g_cdm) return -1;
    void** vt = *static_cast<void***>(g_cdm);
    typedef int (*fn_t)(void*, const stdstr_t*);
    fn_t fn = reinterpret_cast<fn_t>(vt[11]);
    stdstr_t r;
    mkbytes(&r, resp, resp_len);
    int rc = fn(g_cdm, &r);
    std::fprintf(stderr, "[wv] Cdm::handleProvisioningResponse = %d\n", rc);
    if (r.dataplus != r.local) std::free(r.dataplus);
    return rc;
}

extern "C" int wv_generate_request(const char* sid, uint32_t sid_len,
                                   int init_data_type /*0=cenc 1=keyids 2=webm*/,
                                   const uint8_t* pssh, uint32_t pssh_len) {
    std::lock_guard<std::mutex> lk(g_mtx);
    if (!g_cdm || !sid) return -1;
    void** vt = *static_cast<void***>(g_cdm);
    typedef int (*gr_fn)(void*, const stdstr_t*, int, const stdstr_t*);
    gr_fn generateRequest = reinterpret_cast<gr_fn>(vt[19]);

    stdstr_t ssid, init_data;
    mkbytes(&ssid, reinterpret_cast<const uint8_t*>(sid), sid_len);
    mkbytes(&init_data, pssh, pssh_len);
    int rc = generateRequest(g_cdm, &ssid, init_data_type, &init_data);
    if (ssid.dataplus != ssid.local) std::free(ssid.dataplus);
    if (init_data.dataplus != init_data.local) std::free(init_data.dataplus);
    return rc;
}

extern "C" int wv_update(const char* sid, uint32_t sid_len,
                         const uint8_t* resp, uint32_t resp_len) {
    std::lock_guard<std::mutex> lk(g_mtx);
    if (!g_cdm || !sid) return -1;
    void** vt = *static_cast<void***>(g_cdm);
    typedef int (*fn_t)(void*, const stdstr_t*, const stdstr_t*);
    fn_t fn = reinterpret_cast<fn_t>(vt[21]);
    stdstr_t ssid, body;
    mkbytes(&ssid, reinterpret_cast<const uint8_t*>(sid), sid_len);
    mkbytes(&body, resp, resp_len);
    int rc = fn(g_cdm, &ssid, &body);
    std::fprintf(stderr, "[wv] Cdm::update(%u bytes) = %d\n", resp_len, rc);
    if (ssid.dataplus != ssid.local) std::free(ssid.dataplus);
    if (body.dataplus != body.local) std::free(body.dataplus);
    return rc;
}

/* std::map<std::string, KeyStatus> ABI: too much to reproduce by hand just to
 * marshal key statuses back out. Easier to call getKeyStatuses with a fresh
 * empty map object and read its entries via libstdc++'s red-black-tree layout
 * — which is exactly what M1 avoided. Keep this as a TODO and surface pending
 * to WPE instead; EME's first pass only needs to know "some key is usable",
 * which the key_update_callback already signals from onKeyStatusesChange. */
extern "C" int wv_get_key_statuses(const char* sid, uint32_t sid_len,
                                   uint8_t* buf, uint32_t buf_cap, uint32_t* out_len) {
    (void)sid; (void)sid_len; (void)buf; (void)buf_cap;
    if (out_len) *out_len = 0;
    return -1;  /* unsupported for now */
}

extern "C" int wv_close_session(const char* sid, uint32_t sid_len) {
    std::lock_guard<std::mutex> lk(g_mtx);
    if (!g_cdm || !sid) return -1;
    void** vt = *static_cast<void***>(g_cdm);
    typedef int (*fn_t)(void*, const stdstr_t*);
    fn_t fn = reinterpret_cast<fn_t>(vt[27]);
    stdstr_t ssid;
    mkbytes(&ssid, reinterpret_cast<const uint8_t*>(sid), sid_len);
    int rc = fn(g_cdm, &ssid);
    std::fprintf(stderr, "[wv] Cdm::close = %d\n", rc);
    if (ssid.dataplus != ssid.local) std::free(ssid.dataplus);
    return rc;
}

extern "C" void wv_global_shutdown() {
    std::lock_guard<std::mutex> lk(g_mtx);
    /* We don't dlclose — CDM singleton init is expensive and dlclose during
     * process teardown occasionally hangs on this board. */
    g_cdm    = nullptr;
    g_loaded = false;
}

extern "C" bool wv_available() {
    std::lock_guard<std::mutex> lk(g_mtx);
    return g_loaded && g_cdm != nullptr;
}

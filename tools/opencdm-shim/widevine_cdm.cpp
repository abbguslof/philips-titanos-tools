/* widevine_cdm.cpp — thin C wrapper around the stock Widevine CE CDM 16.3/16.4
 * on TPN256E, reusing the ABI layout M1 proved in m1-cdm-harness-p6.c.
 *
 * The CDM is a C++ library whose headers are not shipped with the firmware,
 * so its abstract host interfaces (IStorage, IClock, ITimer, IEventListener)
 * are provided as hand-rolled Itanium-ABI vtables and its own virtual
 * methods are called by vtable slot.
 *
 * The CDM is not thread-safe: every call into it goes through CdmCall, which
 * serialises callers and hands the events a call raised to the registered
 * sink once the call is over.
 */

#include "widevine_cdm.h"

#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dlfcn.h>
#include <fcntl.h>
#include <link.h>
#include <map>
#include <mutex>
#include <string>
#include <sys/stat.h>
#include <sys/types.h>
#include <thread>
#include <unistd.h>
#include <vector>

static void wv_log(const char* fmt, ...) {
    static const bool enabled = []() {
        const char* e = getenv("THUNDER_SHIM_LOG");
        return e && *e && std::strcmp(e, "0") != 0;
    }();
    if (!enabled) return;
    std::va_list ap;
    va_start(ap, fmt);
    std::vfprintf(stderr, fmt, ap);
    std::fputc('\n', stderr);
    va_end(ap);
}

/* ------------------------------------------------- libstdc++ std::string clone */

typedef struct {
    char*    dataplus;
    uint32_t length;
    char     local[16];
} stdstr_t;

static_assert(sizeof(stdstr_t) == sizeof(std::string),
              "stdstr_t mirrors the 32-bit libstdc++ std::string layout");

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
static void freestr(stdstr_t* s) {
    if (s->dataplus != s->local) std::free(s->dataplus);
}

/* ---------------------------------------------- file-backed IStorage vtable */

/* Leaked on purpose, like everything shared with threads that may still be
 * inside the shim while the process exits. */
static std::string& g_store_dir = *new std::string;

static const size_t kMaxStoredFile = 4 * 1024 * 1024;

/* The CDM names its own files (cert.bin, usgtable.bin, ...). Builds the
 * path for one, refusing any name that could leave the storage directory. */
static bool store_path(const stdstr_t* name, const char* suffix, char* path, size_t cap) {
    if (!name || name->length == 0 || name->length > 200) return false;
    bool dots_only = true;
    for (uint32_t i = 0; i < name->length; i++) {
        char c = name->dataplus[i];
        if (c == '/' || c == '\0') return false;
        if (c != '.') dots_only = false;
    }
    if (dots_only) return false;
    int n = std::snprintf(path, cap, "%s/%.*s%s", g_store_dir.c_str(),
                          (int)name->length, name->dataplus, suffix);
    return n > 0 && static_cast<size_t>(n) < cap;
}

/* bool-returning members follow cdm.h: true on success, false on failure.
 * M1 p6 had these inverted but the dtor-at-top vtable bug hid it. With the
 * vtable correct, the CDM now actually sees these returns. */
static bool stg_read(void* /*self*/, const stdstr_t* name, stdstr_t* out) {
    mkempty(out);  /* always leave out in a valid state */
    char path[512];
    if (!store_path(name, "", path, sizeof path)) return false;

    int fd = ::open(path, O_RDONLY | O_CLOEXEC);
    struct stat st;
    bool usable = fd >= 0 && ::fstat(fd, &st) == 0 && S_ISREG(st.st_mode)
               && st.st_size >= 0 && static_cast<uint64_t>(st.st_size) <= kMaxStoredFile;
    wv_log("[wv-stg] read(\"%.*s\") -> %s", (int)name->length, name->dataplus,
           usable ? "FOUND" : (fd >= 0 ? "UNUSABLE" : "ENOENT"));
    if (!usable) {
        if (fd >= 0) ::close(fd);
        return false;
    }

    size_t n = static_cast<size_t>(st.st_size);
    char* buf = n <= 15 ? out->local : static_cast<char*>(std::malloc(n + 1));
    if (!buf) {
        ::close(fd);
        return false;
    }
    size_t got = 0;
    while (got < n) {
        ssize_t r = ::read(fd, buf + got, n - got);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) break;
        got += static_cast<size_t>(r);
    }
    ::close(fd);
    if (got != n) {
        if (buf != out->local) std::free(buf);
        mkempty(out);
        return false;
    }
    if (buf != out->local) {
        buf[n] = 0;
        out->dataplus = buf;
        *reinterpret_cast<uint32_t*>(out->local) = static_cast<uint32_t>(n);
    }
    out->length = static_cast<uint32_t>(n);
    return true;
}

/* Replaces the file atomically: a power cut leaves either the old or the new
 * device certificate or usage table, never a truncated one. */
static bool stg_write(void* /*self*/, const stdstr_t* name, const stdstr_t* data) {
    char path[512], tmp[512];
    if (!store_path(name, "", path, sizeof path) || !store_path(name, ".tmp", tmp, sizeof tmp))
        return false;
    ::mkdir(g_store_dir.c_str(), 0700);

    int fd = ::open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    bool ok = fd >= 0;
    size_t done = 0;
    while (ok && done < data->length) {
        ssize_t w = ::write(fd, data->dataplus + done, data->length - done);
        if (w < 0 && errno == EINTR) continue;
        if (w <= 0) ok = false;
        else done += static_cast<size_t>(w);
    }
    if (ok && ::fsync(fd) != 0) ok = false;
    if (fd >= 0 && ::close(fd) != 0) ok = false;
    if (ok && ::rename(tmp, path) != 0) ok = false;
    if (ok) {
        int dir = ::open(g_store_dir.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        if (dir >= 0) {
            (void)::fsync(dir);
            ::close(dir);
        }
    } else if (fd >= 0) {
        ::unlink(tmp);
    }
    wv_log("[wv-stg] write(\"%.*s\", %u B) -> %s",
           (int)name->length, name->dataplus, data->length, ok ? "OK" : "FAIL");
    return ok;
}
static bool stg_exists(void* /*self*/, const stdstr_t* name) {
    char path[512];
    return store_path(name, "", path, sizeof path) && ::access(path, F_OK) == 0;
}
static bool stg_rm(void* /*self*/, const stdstr_t* name) {
    char path[512];
    return store_path(name, "", path, sizeof path) && ::unlink(path) == 0;
}
static int32_t stg_sz(void* /*self*/, const stdstr_t* name) {
    char path[512];
    struct stat st;
    if (!store_path(name, "", path, sizeof path) || ::stat(path, &st) != 0) return -1;
    return static_cast<int32_t>(st.st_size);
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

/* ------------------------------------------------------------------- IClock */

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

/* ------------------------------------------------------- CDM call + events */

static std::mutex g_mtx;  /* serialises every call into the CDM */

struct QueuedEvent {
    wv_event_kind kind;
    std::string   sid;
    int           msg_type;
    std::string   msg;
    int           has_new_usable;
};

/* Set while this thread is inside a CDM call; the listener callbacks, which
 * the CDM invokes synchronously, append to it. */
static thread_local std::vector<QueuedEvent>* tl_events = nullptr;

static wv_event_sink g_sink      = nullptr;
static void*         g_sink_user = nullptr;

namespace {
class CdmCall {
public:
    CdmCall() : lock_(g_mtx) { tl_events = &events_; }
    ~CdmCall() {
        tl_events = nullptr;
        lock_.unlock();
        if (!g_sink) return;
        for (const QueuedEvent& e : events_) {
            wv_event ev{};
            ev.kind           = e.kind;
            ev.sid            = e.sid.data();
            ev.sid_len        = static_cast<uint32_t>(e.sid.size());
            ev.msg_type       = e.msg_type;
            ev.msg            = reinterpret_cast<const uint8_t*>(e.msg.data());
            ev.msg_len        = static_cast<uint32_t>(e.msg.size());
            ev.has_new_usable = e.has_new_usable;
            g_sink(g_sink_user, &ev);
        }
    }
    CdmCall(const CdmCall&) = delete;
    CdmCall& operator=(const CdmCall&) = delete;

private:
    std::vector<QueuedEvent>     events_;
    std::unique_lock<std::mutex> lock_;
};
} /* anonymous namespace */

/* ------------------------------------------------------ IEventListener vtable */

/* The CDM has no threads of its own, so its events always arrive inside a
 * CdmCall. One that does not would be lost; make that visible. */
static bool event_queue_ready() {
    if (tl_events) return true;
    wv_log("[wv] CDM event raised outside a CDM call; dropped");
    return false;
}

static void evt_onMessage(void* /*self*/, const stdstr_t* sid, int msg_type,
                          const stdstr_t* msg) {
    if (!event_queue_ready() || !sid || !msg) return;
    tl_events->push_back({ WV_EV_MESSAGE,
                           std::string(sid->dataplus, sid->length), msg_type,
                           std::string(msg->dataplus, msg->length), 0 });
}
static void evt_onKSC(void* /*self*/, const stdstr_t* sid, int has_new) {
    if (!event_queue_ready() || !sid) return;
    tl_events->push_back({ WV_EV_KEYS_CHANGE,
                           std::string(sid->dataplus, sid->length), 0,
                           std::string(), has_new & 1 });
}
static void evt_onRC(void* /*self*/, const stdstr_t* sid) {
    if (!event_queue_ready() || !sid) return;
    tl_events->push_back({ WV_EV_REMOVE_COMPLETE,
                           std::string(sid->dataplus, sid->length), 0,
                           std::string(), 0 });
}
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

/* ------------------------------------------------------------------ ITimer */

/* The CDM drives licence renewal and key expiry from a host timer: it asks
 * for one callback per client at a time and re-arms it from the callback. */
namespace {
struct PendingTimer {
    std::chrono::steady_clock::time_point due;
    void*                                 context;
};
struct TimerState {
    std::mutex                    mtx;
    std::condition_variable       cv;
    std::map<void*, PendingTimer> pending;  /* client -> its one timer */
    bool                          thread_started = false;
};
/* Leaked on purpose: the detached timer thread may still wait on it at exit. */
TimerState& timers() {
    static TimerState* state = new TimerState;
    return *state;
}

void fire_timer(void* client, std::chrono::steady_clock::time_point due) {
    CdmCall call;
    void* context;
    {
        TimerState& t = timers();
        std::lock_guard<std::mutex> lk(t.mtx);
        auto it = t.pending.find(client);
        /* Cancelled or re-armed while this thread waited for the CDM lock. */
        if (it == t.pending.end() || it->second.due != due) return;
        context = it->second.context;
        t.pending.erase(it);
    }
    /* ITimerClient::onTimerExpired is the client's first virtual. */
    typedef void (*expired_fn)(void*, void*);
    expired_fn fn = reinterpret_cast<expired_fn>((*static_cast<void***>(client))[0]);
    static bool logged = false;
    if (!logged) {
        logged = true;
        wv_log("[wv-timer] first expiry delivered to the CDM");
    }
    fn(client, context);
}

void timer_thread_main() {
    TimerState& t = timers();
    std::unique_lock<std::mutex> lk(t.mtx);
    for (;;) {
        if (t.pending.empty()) {
            t.cv.wait(lk);
            continue;
        }
        auto next = t.pending.begin();
        for (auto it = t.pending.begin(); it != t.pending.end(); ++it)
            if (it->second.due < next->second.due) next = it;
        auto due = next->second.due;
        if (std::chrono::steady_clock::now() < due) {
            t.cv.wait_until(lk, due);
            continue;
        }
        void* client = next->first;
        lk.unlock();
        fire_timer(client, due);
        lk.lock();
    }
}
} /* anonymous namespace */

static void tmr_set(void* /*self*/, int64_t delay_ms, void* client, void* context) {
    TimerState& t = timers();
    std::lock_guard<std::mutex> lk(t.mtx);
    const int64_t kMaxDelayMs = 30LL * 24 * 3600 * 1000;  /* keeps the deadline representable */
    if (delay_ms < 0) delay_ms = 0;
    if (delay_ms > kMaxDelayMs) delay_ms = kMaxDelayMs;
    t.pending[client] = { std::chrono::steady_clock::now()
                              + std::chrono::milliseconds(delay_ms),
                          context };
    if (!t.thread_started) {
        t.thread_started = true;
        wv_log("[wv-timer] CDM armed its timer (%lld ms); starting the timer thread",
               static_cast<long long>(delay_ms));
        std::thread(timer_thread_main).detach();
    }
    t.cv.notify_all();
}
static void tmr_cancel(void* /*self*/, void* client) {
    TimerState& t = timers();
    std::lock_guard<std::mutex> lk(t.mtx);
    t.pending.erase(client);
}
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

/* ------------------------------------------------------- CDM object + bind */

typedef void* (*create_fn)(void* /*IEventListener*/, void* /*IStorage*/, int /*privacy*/);
typedef int   (*init_fn)(int /*SecureOutputType*/, const void* /*ClientInfo*/,
                         void* /*IStorage*/, void* /*IClock*/, void* /*ITimer*/,
                         int /*LogLevel*/);
typedef const char* (*version_fn)(void);
typedef void (*set_uuid_fn)(const void* /*16-byte uuid*/);

typedef struct { void* vptr; } Obj;

static bool        g_loaded = false;
static void*       g_hw     = nullptr;   /* libwvsrvapi */
static void*       g_hc     = nullptr;   /* libwidevine_ce_cdm_shared */
static void*       g_cdm    = nullptr;   /* Cdm* */

/* Slots of widevine::Cdm's vtable, in cdm.h declaration order after the
 * inherited ITimerClient::onTimerExpired (0) and the destructor pair (1, 2). */
enum {
    kVtSetServiceCertificate       = 3,
    kVtIsProvisioned               = 9,
    kVtGetProvisioningRequest      = 10,
    kVtHandleProvisioningResponse  = 11,
    kVtCreateSession               = 18,
    kVtGenerateRequest             = 19,
    kVtUpdate                      = 21,
    kVtGetKeyStatuses              = 24,
    kVtClose                       = 27,
    kVtDecryptInSession            = 31,
};

static void** cdm_vtable() { return *static_cast<void***>(g_cdm); }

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
                              wv_event_sink sink,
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
    ::mkdir(g_store_dir.c_str(), 0700);
    g_sink      = sink;
    g_sink_user = user;

    g_hw = ::dlopen(wvsrv_path, RTLD_NOW | RTLD_GLOBAL);
    if (!g_hw) { wv_log("[wv] dlopen(%s): %s", wvsrv_path, ::dlerror()); return 1; }
    g_hc = ::dlopen(cdm_path, RTLD_NOW | RTLD_GLOBAL);
    if (!g_hc) { wv_log("[wv] dlopen(%s): %s", cdm_path, ::dlerror()); return 2; }

    version_fn  ver      = reinterpret_cast<version_fn>(::dlsym(g_hc,
        "_ZN8widevine3Cdm7versionEv"));
    set_uuid_fn set_uuid = reinterpret_cast<set_uuid_fn>(::dlsym(g_hw,
        "WV_Platform_SetUUID"));
    init_fn     init     = reinterpret_cast<init_fn>(::dlsym(g_hc,
        "_ZN8widevine3Cdm10initializeENS0_16SecureOutputTypeERKNS0_10ClientInfoEPNS0_8IStorageEPNS0_6IClockEPNS0_6ITimerENS0_8LogLevelE"));
    create_fn   create   = reinterpret_cast<create_fn>(::dlsym(g_hc,
        "_ZN8widevine3Cdm6createEPNS0_14IEventListenerEPNS0_8IStorageEb"));
    if (!ver || !init || !create) {
        wv_log("[wv] missing symbol version=%p init=%p create=%p",
               (void*)ver, (void*)init, (void*)create);
        return 3;
    }
    wv_log("[wv] version = %s", ver());

    /* BUG-1 FIX: Cdm::initialize/create store these pointers process-wide
     * (storage+clock+timer in a static engine, listener+storage in the Cdm).
     * If we put them on the stack they're freed when wv_global_init returns,
     * and OpenSession later dereferences garbage vtables (that's the SIGSEGV
     * we hit in the previous build). Must live for the lifetime of the CDM. */
    /* ClientInfo, in cdm.h field order. It is sent to licence servers as the
     * client identification, so it describes the host and carries nothing
     * about the user. */
    static stdstr_t ci[6];
    static bool     ci_ready = false;
    if (!ci_ready) {
        mkstr(&ci[0], "opencdm-shim");       /* product_name */
        mkstr(&ci[1], "TP Vision");          /* company_name (device maker) */
        mkstr(&ci[2], "TPN256E");            /* device_name */
        mkstr(&ci[3], "TPN256E");            /* model_name */
        mkstr(&ci[4], "armhf");              /* arch_name */
        mkstr(&ci[5], "opencdm-shim 0.2");   /* build_info */
        ci_ready = true;
    }

    static Obj stg_obj = { reinterpret_cast<char*>(&stg_vt) + 8 };
    static Obj clk_obj = { reinterpret_cast<char*>(&clk_vt) + 8 };
    static Obj tmr_obj = { reinterpret_cast<char*>(&tmr_vt) + 8 };
    static Obj evt_obj = { reinterpret_cast<char*>(&evt_vt) + 8 };

    /* CDM log verbosity: -1 silent, 0 errors ... 4 verbose. */
    int log_level = 0;
    if (const char* e = getenv("THUNDER_WV_LOGLEVEL")) log_level = std::atoi(e);

    /* Call order matches M1 p6 exactly: init -> SetUUID -> create.
     * SecureOutputType=0 (kOpaqueHandle) is what M1 proved. */
    int st = init(/*kOpaqueHandle*/ 0, &ci[0], &stg_obj, &clk_obj, &tmr_obj, log_level);
    wv_log("[wv] Cdm::initialize = %d", st);
    if (st != 0 && st != 101 /* kNeedsDeviceCertificate */) return 10 + st;

    if (set_uuid) {
        uint8_t uuid[16];
        if (!parse_uuid_hex(uuid_hex, uuid)) {
            wv_log("[wv] bad uuid hex %s", uuid_hex);
            return 4;
        }
        set_uuid(uuid);
        wv_log("[wv] WV_Platform_SetUUID(%s) ok", uuid_hex);
    } else {
        wv_log("[wv] WV_Platform_SetUUID symbol missing — using default");
    }

    g_cdm = create(&evt_obj, &stg_obj, 0 /*privacy_mode*/);
    wv_log("[wv] Cdm::create = %p", g_cdm);
    if (!g_cdm) return 20;

    g_loaded = true;
    return 0;
}

extern "C" int wv_create_session(char* out_sid, uint32_t out_cap, uint32_t* out_len,
                                 int session_type) {
    CdmCall call;
    if (!g_cdm) return -1;
    typedef int (*fn_t)(void*, int, stdstr_t*);
    fn_t fn = reinterpret_cast<fn_t>(cdm_vtable()[kVtCreateSession]);

    stdstr_t sid;
    mkempty(&sid);
    int rc = fn(g_cdm, session_type, &sid);
    if (rc == 0) {
        uint32_t copy = sid.length < out_cap ? sid.length : (out_cap ? out_cap - 1 : 0);
        if (out_sid && out_cap) {
            std::memcpy(out_sid, sid.dataplus, copy);
            out_sid[copy] = 0;
        }
        if (out_len) *out_len = sid.length;
    }
    freestr(&sid);
    return rc;
}

extern "C" bool wv_is_provisioned() {
    CdmCall call;
    if (!g_cdm) return false;
    typedef bool (*fn_t)(void*);
    fn_t fn = reinterpret_cast<fn_t>(cdm_vtable()[kVtIsProvisioned]);
    bool rc = fn(g_cdm);
    wv_log("[wv] Cdm::isProvisioned = %d", (int)rc);
    return rc;
}

extern "C" int wv_get_provisioning_request(uint8_t* buf, uint32_t cap, uint32_t* out_len) {
    CdmCall call;
    if (!g_cdm) return -1;
    typedef int (*fn_t)(void*, stdstr_t*);
    fn_t fn = reinterpret_cast<fn_t>(cdm_vtable()[kVtGetProvisioningRequest]);
    stdstr_t req;
    mkempty(&req);
    int rc = fn(g_cdm, &req);
    wv_log("[wv] Cdm::getProvisioningRequest = %d len=%u", rc, req.length);
    if (rc == 0) {
        uint32_t copy = req.length < cap ? req.length : cap;
        if (buf && cap) std::memcpy(buf, req.dataplus, copy);
        if (out_len) *out_len = req.length;
    }
    freestr(&req);
    return rc;
}

extern "C" int wv_handle_provisioning_response(const uint8_t* resp, uint32_t resp_len) {
    CdmCall call;
    if (!g_cdm) return -1;
    typedef int (*fn_t)(void*, const stdstr_t*);
    fn_t fn = reinterpret_cast<fn_t>(cdm_vtable()[kVtHandleProvisioningResponse]);
    stdstr_t r;
    mkbytes(&r, resp, resp_len);
    int rc = fn(g_cdm, &r);
    wv_log("[wv] Cdm::handleProvisioningResponse = %d", rc);
    freestr(&r);
    return rc;
}

/* The CE API does not hand out the provisioning endpoint the CDM was built
 * with, so it is read from the loaded library's own read-only data. */
namespace {
const char kProvisioningUrlPrefix[] = "https://www.googleapis.com/certificateprovisioning/";

struct UrlSearch {
    uintptr_t   base;
    const char* name;
    std::string url;
};

int find_provisioning_url(struct dl_phdr_info* info, size_t /*size*/, void* data) {
    auto* search = static_cast<UrlSearch*>(data);
    if (info->dlpi_addr != search->base) return 0;
    if (!info->dlpi_name || std::strcmp(info->dlpi_name, search->name) != 0) return 0;
    for (int i = 0; i < info->dlpi_phnum; i++) {
        const ElfW(Phdr)& ph = info->dlpi_phdr[i];
        if (ph.p_type != PT_LOAD || !(ph.p_flags & PF_R)) continue;
        const char* start = reinterpret_cast<const char*>(info->dlpi_addr + ph.p_vaddr);
        const char* hit = static_cast<const char*>(
            ::memmem(start, ph.p_memsz, kProvisioningUrlPrefix, sizeof(kProvisioningUrlPrefix) - 1));
        if (!hit) continue;
        size_t room = static_cast<size_t>(start + ph.p_memsz - hit);
        size_t len  = ::strnlen(hit, room);
        if (len < room) search->url.assign(hit, len);
        break;
    }
    return 1;
}
} /* anonymous namespace */

extern "C" int wv_default_provisioning_url(char* buf, uint32_t buf_cap) {
    if (!g_hc || !buf || !buf_cap) return -1;
    struct link_map* lm = nullptr;
    if (::dlinfo(g_hc, RTLD_DI_LINKMAP, &lm) != 0 || !lm) return -1;
    UrlSearch search{ static_cast<uintptr_t>(lm->l_addr), lm->l_name ? lm->l_name : "", std::string() };
    ::dl_iterate_phdr(find_provisioning_url, &search);
    if (search.url.empty() || search.url.size() >= buf_cap) return -1;
    std::memcpy(buf, search.url.c_str(), search.url.size() + 1);
    return 0;
}

extern "C" int wv_set_service_certificate(const uint8_t* cert, uint32_t cert_len) {
    CdmCall call;
    if (!g_cdm) return -1;
    typedef int (*fn_t)(void*, int, const stdstr_t*);
    fn_t fn = reinterpret_cast<fn_t>(cdm_vtable()[kVtSetServiceCertificate]);
    stdstr_t c;
    mkbytes(&c, cert, cert_len);
    /* Role 2 = licensing service. "All services" would also replace the
     * certificate the CDM uses towards Google's provisioning service. */
    int rc = fn(g_cdm, 2, &c);
    wv_log("[wv] Cdm::setServiceCertificate(%u bytes) = %d", cert_len, rc);
    freestr(&c);
    return rc;
}

extern "C" int wv_generate_request(const char* sid, uint32_t sid_len,
                                   int init_data_type,
                                   const uint8_t* init_data, uint32_t init_data_len) {
    CdmCall call;
    if (!g_cdm || !sid) return -1;
    typedef int (*fn_t)(void*, const stdstr_t*, int, const stdstr_t*);
    fn_t fn = reinterpret_cast<fn_t>(cdm_vtable()[kVtGenerateRequest]);

    stdstr_t ssid, data;
    mkbytes(&ssid, reinterpret_cast<const uint8_t*>(sid), sid_len);
    mkbytes(&data, init_data, init_data_len);
    int rc = fn(g_cdm, &ssid, init_data_type, &data);
    wv_log("[wv] Cdm::generateRequest(%u bytes) = %d", init_data_len, rc);
    freestr(&ssid);
    freestr(&data);
    return rc;
}

extern "C" int wv_update(const char* sid, uint32_t sid_len,
                         const uint8_t* resp, uint32_t resp_len) {
    CdmCall call;
    if (!g_cdm || !sid) return -1;
    typedef int (*fn_t)(void*, const stdstr_t*, const stdstr_t*);
    fn_t fn = reinterpret_cast<fn_t>(cdm_vtable()[kVtUpdate]);
    stdstr_t ssid, body;
    mkbytes(&ssid, reinterpret_cast<const uint8_t*>(sid), sid_len);
    mkbytes(&body, resp, resp_len);
    int rc = fn(g_cdm, &ssid, &body);
    wv_log("[wv] Cdm::update(%u bytes) = %d", resp_len, rc);
    freestr(&ssid);
    freestr(&body);
    return rc;
}

extern "C" int wv_get_key_statuses(const char* sid, uint32_t sid_len,
                                   wv_key_status_cb cb, void* user,
                                   uint64_t* generation) {
    /* Layout-compatible with the CDM's std::map<std::string, KeyStatus>: the
     * mapped enum is int-sized on this ABI, and both sides run on the one
     * libstdc++ in the process. */
    std::map<std::string, int> statuses;
    int rc;
    {
        CdmCall call;
        if (!g_cdm || !sid) return -1;
        typedef int (*fn_t)(void*, const stdstr_t*, std::map<std::string, int>*);
        fn_t fn = reinterpret_cast<fn_t>(cdm_vtable()[kVtGetKeyStatuses]);
        stdstr_t ssid;
        mkbytes(&ssid, reinterpret_cast<const uint8_t*>(sid), sid_len);
        rc = fn(g_cdm, &ssid, &statuses);
        freestr(&ssid);
        static uint64_t reads = 0;  /* guarded by the CDM lock */
        if (generation) *generation = ++reads;
    }
    wv_log("[wv] Cdm::getKeyStatuses = %d keys=%zu", rc, statuses.size());
    if (rc == 0 && cb) {
        for (const auto& kv : statuses)
            cb(user, reinterpret_cast<const uint8_t*>(kv.first.data()),
               static_cast<uint32_t>(kv.first.size()), kv.second);
    }
    return rc;
}

/* Field-for-field mirrors of the argument structs Cdm::decrypt takes. */
namespace {
struct CdmInputBuffer {
    const uint8_t*      iv;
    uint32_t            iv_length;
    const uint8_t*      data;
    uint32_t            data_length;
    const wv_subsample* subsamples;
    uint32_t            subsamples_length;
};
struct CdmOutputBuffer {
    void*    data;
    uint32_t data_offset;
    uint32_t data_length;
};
struct CdmSample {
    CdmInputBuffer  input;
    CdmOutputBuffer output;
};
struct CdmDecryptionBatch {
    const CdmSample* samples;
    uint32_t         samples_length;
    const uint8_t*   key_id;
    uint32_t         key_id_length;
    uint32_t         encrypted_blocks;
    uint32_t         clear_blocks;
    bool             is_secure;
    int              encryption_scheme;
    bool             is_video;
};
static_assert(sizeof(CdmSample) == 36 && sizeof(CdmDecryptionBatch) == 36,
              "mirrors the CDM's 32-bit struct layout");
} /* anonymous namespace */

extern "C" int wv_decrypt(const char* sid, uint32_t sid_len,
                          const uint8_t* key_id, uint32_t key_id_len,
                          const uint8_t* iv,
                          const uint8_t* data, uint32_t data_len,
                          const wv_subsample* subsamples, uint32_t subsample_count,
                          int scheme, uint32_t crypt_blocks, uint32_t skip_blocks,
                          uint8_t* out) {
    CdmCall call;
    if (!g_cdm || !sid) return -1;
    typedef int (*fn_t)(void*, const stdstr_t*, const CdmDecryptionBatch*);
    fn_t fn = reinterpret_cast<fn_t>(cdm_vtable()[kVtDecryptInSession]);

    CdmSample sample{};
    sample.input.iv                = iv;
    sample.input.iv_length         = 16;
    sample.input.data              = data;
    sample.input.data_length       = data_len;
    sample.input.subsamples        = subsamples;
    sample.input.subsamples_length = subsample_count;
    sample.output.data             = out;
    sample.output.data_length      = data_len;

    CdmDecryptionBatch batch{};
    batch.samples           = &sample;
    batch.samples_length    = 1;
    batch.key_id            = key_id;
    batch.key_id_length     = key_id_len;
    batch.encrypted_blocks  = crypt_blocks;
    batch.clear_blocks      = skip_blocks;
    batch.is_secure         = false;  /* out is ordinary memory */
    batch.encryption_scheme = scheme;
    batch.is_video          = true;

    stdstr_t ssid;
    mkbytes(&ssid, reinterpret_cast<const uint8_t*>(sid), sid_len);
    int rc = fn(g_cdm, &ssid, &batch);
    freestr(&ssid);
    return rc;
}

extern "C" int wv_close_session(const char* sid, uint32_t sid_len) {
    CdmCall call;
    if (!g_cdm || !sid) return -1;
    typedef int (*fn_t)(void*, const stdstr_t*);
    fn_t fn = reinterpret_cast<fn_t>(cdm_vtable()[kVtClose]);
    stdstr_t ssid;
    mkbytes(&ssid, reinterpret_cast<const uint8_t*>(sid), sid_len);
    int rc = fn(g_cdm, &ssid);
    wv_log("[wv] Cdm::close = %d", rc);
    freestr(&ssid);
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

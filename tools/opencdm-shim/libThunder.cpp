/* libThunder.cpp — the OpenCDM ("ocdm") C API over the TV's stock Widevine
 * CE CDM 16.3/16.4, as consumed by WPE WebKit 2.42.5 built with
 * ENABLE_THUNDER=ON (see open_cdm.h).
 *
 * Each OpenCDM session maps onto one widevine::Cdm session. CDM events
 * (licence requests, key status changes) reach WPE through the per-session
 * callbacks. WPE only queues work onto its main thread from those callbacks,
 * so they are raised from whichever thread the CDM event surfaced on.
 */

#include "open_cdm.h"
#include "open_cdm_adapter.h"
#include "https_post.h"
#include "widevine_cdm.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

/* ----------------------------------------------------------------- Logging */

void shim_log(const char* fmt, ...) {
    static const bool enabled = []() {
        const char* e = getenv("THUNDER_SHIM_LOG");
        return e && *e && std::strcmp(e, "0") != 0;
    }();
    if (!enabled) return;
    static FILE* fp = []() -> FILE* {
        const char* p = getenv("THUNDER_SHIM_LOG_FILE");
        FILE* f = p ? fopen(p, "a") : nullptr;
        return f ? f : stderr;
    }();
    std::va_list ap;
    va_start(ap, fmt);
    fprintf(fp, "[Thunder] ");
    vfprintf(fp, fmt, ap);
    fputc('\n', fp);
    fflush(fp);
    va_end(ap);
}

/* ------------------------------------------------------ Systems / sessions */

const int kNeedsDeviceCertificate = 101;  /* widevine::Cdm::Status */

struct OpenCDMSystemImpl {
    std::string keySystem;
    uint64_t    id = 0;  /* never reused, unlike the object's address */
};

struct OpenCDMSessionImpl {
    uint64_t                system_id = 0;  /* OpenCDMSystemImpl::id it was made for */
    LicenseType             type = Temporary;
    std::string             initDataType;
    std::vector<uint8_t>    initData;
    OpenCDMSessionCallbacks cb{};
    void*                   userData = nullptr;

    /* Guarded by g_reg_mtx from here on. */
    std::string sessionId;        /* CDM session id; a placeholder while
                                     awaiting_provisioning */
    int         refcount = 1;     /* one per handle given to WPE */
    bool        open = false;     /* a CDM session exists under sessionId */
    bool        awaiting_provisioning = false;
    bool        callbacks_live = true;
    unsigned    events = 0;       /* CDM events routed to this session */
    unsigned    messages = 0;     /* ... of which messages */
    uint64_t    keys_generation = 0;  /* of the CDM read that produced keys */
    std::map<std::string, KeyStatus> keys;
};

/* Sessions by CDM session id. WPE callbacks are raised with g_reg_mtx held,
 * so once a session is detached under that lock none is in flight. Never
 * call into wv_* while holding it.
 *
 * All three are leaked on purpose: streaming and timer threads can still be
 * inside the shim while the process runs its exit-time destructors. */
std::mutex&              g_reg_mtx = *new std::mutex;
std::condition_variable& g_keys_cv = *new std::condition_variable;
std::unordered_map<std::string, OpenCDMSessionImpl*>& g_sessions =
    *new std::unordered_map<std::string, OpenCDMSessionImpl*>;

inline OpenCDMSessionImpl* ref(OpenCDMSession* s)      { return reinterpret_cast<OpenCDMSessionImpl*>(s); }
inline OpenCDMSession*     wrap(OpenCDMSessionImpl* s) { return reinterpret_cast<OpenCDMSession*>(s); }

/* widevine::Cdm::SessionType numbers the two persistent kinds the other way
 * round from OpenCDM's LicenseType. */
int cdm_session_type(LicenseType type) {
    switch (type) {
    case PersistentLicense:     return 1;
    case PersistentUsageRecord: return 2;
    default:                    return 0;
    }
}

int cdm_init_data_type(const std::string& type) {
    if (type == "keyids") return 1;
    if (type == "webm")   return 2;
    return 0;  /* cenc; cbcs shares it */
}

KeyStatus ocdm_key_status(int cdm_status) {
    switch (cdm_status) {
    case 0:  return Usable;
    case 1:  return Expired;
    case 2:  return OutputRestricted;
    case 3:  return StatusPending;
    case 5:  return Released;
    default: return InternalError;
    }
}

/* WPE reads an optional "<digit>:Type:" prefix as the EME message type:
 * 0 request, 1 renewal, 2 release, 3 individualization. Caller holds
 * g_reg_mtx. */
void send_challenge(OpenCDMSessionImpl* s, int type, const uint8_t* data, uint32_t len) {
    if (!s->callbacks_live || !s->cb.process_challenge_callback) return;
    static const char kTag[] = ":Type:";
    std::vector<uint8_t> msg;
    msg.reserve(len + 7);
    msg.push_back(static_cast<uint8_t>('0' + type));
    msg.insert(msg.end(), kTag, kTag + 6);
    msg.insert(msg.end(), data, data + len);
    if (msg.size() > UINT16_MAX) {
        shim_log("challenge of %zu bytes exceeds the OpenCDM callback limit", msg.size());
        if (s->cb.error_message_callback)
            s->cb.error_message_callback(wrap(s), s->userData, "challenge too large");
        return;
    }
    s->cb.process_challenge_callback(wrap(s), s->userData, "", msg.data(),
                                     static_cast<uint16_t>(msg.size()));
}

void report_error(OpenCDMSessionImpl* s, const char* message) {
    shim_log("%s", message);
    std::lock_guard<std::mutex> lk(g_reg_mtx);
    if (s->callbacks_live && s->cb.error_message_callback)
        s->cb.error_message_callback(wrap(s), s->userData, message);
}

void collect_key(void* user, const uint8_t* key_id, uint32_t len, int status) {
    auto* keys = static_cast<std::map<std::string, KeyStatus>*>(user);
    (*keys)[std::string(reinterpret_cast<const char*>(key_id), len)] = ocdm_key_status(status);
}

/* Reads the session's key statuses from the CDM and announces them to WPE,
 * which completes a pending update() on the closing keys_updated call. */
void publish_key_statuses(const std::string& sid) {
    std::map<std::string, KeyStatus> keys;
    uint64_t generation = 0;
    int rc = wv_get_key_statuses(sid.data(), static_cast<uint32_t>(sid.size()),
                                 collect_key, &keys, &generation);

    std::lock_guard<std::mutex> lk(g_reg_mtx);
    auto it = g_sessions.find(sid);
    if (it == g_sessions.end()) return;
    OpenCDMSessionImpl* s = it->second;
    if (rc == 0) {
        /* Another thread read the CDM after this one and has already
         * published; its announcement stands. */
        if (generation < s->keys_generation) return;
        s->keys = std::move(keys);
        s->keys_generation = generation;
    }
    shim_log("key statuses: rc=%d, %zu key(s)", rc, s->keys.size());
    g_keys_cv.notify_all();
    if (!s->callbacks_live) return;
    if (s->cb.key_update_callback) {
        for (const auto& kv : s->keys) {
            if (kv.first.size() > UINT8_MAX) continue;
            s->cb.key_update_callback(wrap(s), s->userData,
                                      reinterpret_cast<const uint8_t*>(kv.first.data()),
                                      static_cast<uint8_t>(kv.first.size()));
        }
    }
    if (s->cb.keys_updated_callback)
        s->cb.keys_updated_callback(wrap(s), s->userData);
}

void on_cdm_event(void* /*user*/, const wv_event* ev) {
    std::string sid(ev->sid, ev->sid_len);
    {
        std::lock_guard<std::mutex> lk(g_reg_mtx);
        auto it = g_sessions.find(sid);
        if (it == g_sessions.end()) {
            shim_log("CDM event %d for a session that is gone", (int)ev->kind);
            return;
        }
        OpenCDMSessionImpl* s = it->second;
        s->events++;
        if (ev->kind == WV_EV_MESSAGE) {
            s->messages++;
            shim_log("CDM message type=%d len=%u", ev->msg_type, ev->msg_len);
            send_challenge(s, ev->msg_type, ev->msg, ev->msg_len);
        }
    }
    if (ev->kind == WV_EV_KEYS_CHANGE) publish_key_statuses(sid);
}

void load_widevine_once() {
    static std::once_flag once;
    std::call_once(once, []() {
        const char* wvsrv = getenv("THUNDER_WVSRV_PATH");
        const char* cdm   = getenv("THUNDER_CDM_PATH");
        const char* uuid  = getenv("THUNDER_WV_UUID");
        const char* store = getenv("THUNDER_WV_STORAGE");
        if (!wvsrv) wvsrv = "/mtd_apexe/board/lib/libwvsrvapi.so";
        if (!cdm)   cdm   = "/mtd_apexe/board/lib/libwidevine_ce_cdm_shared.so";

        int rc = wv_global_init(wvsrv, cdm, uuid, store, on_cdm_event, nullptr);
        shim_log("widevine init rc=%d, available=%d", rc, (int)wv_available());
    });
}

/* Unregisters the session and silences its callbacks. Caller holds
 * g_reg_mtx and closes the CDM session afterwards if *was_open. */
void detach_locked(OpenCDMSessionImpl* s, std::string* sid, bool* was_open) {
    s->callbacks_live = false;
    *was_open = s->open;
    s->open = false;
    *sid = s->sessionId;
    auto it = g_sessions.find(*sid);
    if (it != g_sessions.end() && it->second == s) g_sessions.erase(it);
    s->keys.clear();
}

void close_cdm_session(OpenCDMSessionImpl* s) {
    std::string sid;
    bool was_open = false;
    {
        std::lock_guard<std::mutex> lk(g_reg_mtx);
        detach_locked(s, &sid, &was_open);
    }
    if (was_open) (void)wv_close_session(sid.data(), static_cast<uint32_t>(sid.size()));
}

void session_release(OpenCDMSessionImpl* s) {
    std::string sid;
    bool was_open = false;
    {
        std::lock_guard<std::mutex> lk(g_reg_mtx);
        if (--s->refcount > 0) return;
        detach_locked(s, &sid, &was_open);
    }
    if (was_open) (void)wv_close_session(sid.data(), static_cast<uint32_t>(sid.size()));
    delete s;
}

/* ------------------------------------------------------------ Provisioning */

/* THUNDER_WV_PROVISION=app hands the provisioning request to the page as an
 * EME individualization-request instead of fetching the certificate here. */
bool app_assisted_provisioning() {
    const char* mode = getenv("THUNDER_WV_PROVISION");
    return mode && std::strcmp(mode, "app") == 0;
}

bool is_base64url(const uint8_t* data, uint32_t len) {
    for (uint32_t i = 0; i < len; i++) {
        uint8_t c = data[i];
        bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')
               || c == '-' || c == '_' || c == '=';
        if (!ok) return false;
    }
    return len != 0;
}

bool request_device_certificate() {
    std::string url;
    const char* override_url = getenv("THUNDER_WV_PROVISION_URL");
    if (override_url && *override_url) {
        url = override_url;
    } else {
        char buf[512];
        if (wv_default_provisioning_url(buf, sizeof buf) != 0) {
            shim_log("provisioning: no endpoint found in the CDM; set THUNDER_WV_PROVISION_URL");
            return false;
        }
        url = buf;
    }

    std::vector<uint8_t> req(16 * 1024);
    uint32_t len = 0;
    int rc = wv_get_provisioning_request(req.data(), static_cast<uint32_t>(req.size()), &len);
    if (rc != 0 || len > req.size() || !is_base64url(req.data(), len)) {
        shim_log("provisioning: unusable request (rc=%d len=%u)", rc, len);
        return false;
    }

    /* Widevine's provisioning protocol: the base64url request rides in the
     * signedRequest query parameter and the POST body stays empty. */
    url += url.find('?') == std::string::npos ? '?' : '&';
    url += "signedRequest=";
    url.append(reinterpret_cast<const char*>(req.data()), len);

    HttpsResult res;
    if (!https_post(url, std::string(), "application/json", &res)) {
        shim_log("provisioning: request failed: %s", res.error.c_str());
        return false;
    }
    if (res.status != 200) {
        shim_log("provisioning: HTTP %ld (%zu byte body)", res.status, res.body.size());
        return false;
    }
    rc = wv_handle_provisioning_response(reinterpret_cast<const uint8_t*>(res.body.data()),
                                         static_cast<uint32_t>(res.body.size()));
    shim_log("provisioning: response of %zu bytes handled, rc=%d", res.body.size(), rc);
    return rc == 0;
}

/* Gets this CDM storage a device certificate ("direct individualization").
 * Failed attempts back off so a retrying page cannot hammer the service. */
bool provision_device() {
    static std::mutex mtx;
    static std::chrono::steady_clock::time_point retry_after;
    static int failures = 0;
    std::lock_guard<std::mutex> lk(mtx);

    if (wv_is_provisioned()) return true;  /* another session got there first */
    if (failures && std::chrono::steady_clock::now() < retry_after) {
        shim_log("provisioning: backing off after %d failed attempt(s)", failures);
        return false;
    }
    if (request_device_certificate()) {
        failures = 0;
        return true;
    }
    failures++;
    int shift = failures > 6 ? 5 : failures - 1;  /* 30 s doubling to 16 min */
    retry_after = std::chrono::steady_clock::now() + std::chrono::seconds(30 << shift);
    return false;
}

OpenCDMError begin_app_provisioning(OpenCDMSessionImpl* s, OpenCDMSession** sessionOut) {
    std::vector<uint8_t> req(16 * 1024);
    uint32_t len = 0;
    int rc = wv_get_provisioning_request(req.data(), static_cast<uint32_t>(req.size()), &len);
    if (rc != 0 || len > req.size()) {
        delete s;
        return ERROR_FAIL;
    }
    static unsigned counter = 0;
    std::lock_guard<std::mutex> lk(g_reg_mtx);
    s->sessionId = "provisioning-" + std::to_string(++counter);
    s->awaiting_provisioning = true;
    g_sessions[s->sessionId] = s;
    send_challenge(s, 3, req.data(), len);
    *sessionOut = wrap(s);
    return ERROR_NONE;
}

/* The page answered an individualization-request: install the certificate,
 * then open the real CDM session and let its licence request follow. */
OpenCDMError finish_app_provisioning(OpenCDMSessionImpl* s, const uint8_t* response, uint32_t len) {
    int rc = wv_handle_provisioning_response(response, len);
    if (rc != 0) {
        report_error(s, "provisioning response rejected");
        return ERROR_FAIL;
    }

    char sid[256];
    uint32_t sid_len = 0;
    rc = wv_create_session(sid, sizeof sid, &sid_len, cdm_session_type(s->type));
    if (rc != 0 || sid_len >= sizeof sid) {
        report_error(s, "createSession failed after provisioning");
        return ERROR_FAIL;
    }
    std::string real(sid, sid_len);
    unsigned messages_before;
    {
        std::lock_guard<std::mutex> lk(g_reg_mtx);
        g_sessions.erase(s->sessionId);
        s->sessionId = real;
        s->awaiting_provisioning = false;
        s->open = true;
        g_sessions[real] = s;
        messages_before = s->messages;
    }
    rc = wv_generate_request(real.data(), static_cast<uint32_t>(real.size()),
                             cdm_init_data_type(s->initDataType),
                             s->initData.data(), static_cast<uint32_t>(s->initData.size()));
    bool got_request;
    {
        std::lock_guard<std::mutex> lk(g_reg_mtx);
        got_request = s->messages != messages_before;
    }
    if (rc != 0 || !got_request) {
        report_error(s, "generateRequest failed after provisioning");
        return ERROR_FAIL;
    }
    return ERROR_NONE;
}

} /* anonymous namespace */

/* =================================================================== API */

extern "C" {

OpenCDMError opencdm_is_type_supported(const char* keySystem, const char* mimeType) {
    shim_log("is_type_supported(ks=%s, mt=%s)", keySystem ? keySystem : "?", mimeType ? mimeType : "?");
    if (!keySystem) return ERROR_KEYSYSTEM_NOT_SUPPORTED;
    /* WPE CDMPrivateThunder inverts this: 0 = supported, nonzero = not. */
    if (std::strncmp(keySystem, "com.widevine.alpha", 18) == 0) return ERROR_NONE;
    return ERROR_KEYSYSTEM_NOT_SUPPORTED;
}

OpenCDMSystem* opencdm_create_system(const char* keySystem) {
    shim_log("create_system(ks=%s)", keySystem ? keySystem : "?");
    if (!keySystem) return nullptr;
    if (std::strncmp(keySystem, "com.widevine.alpha", 18) != 0) {
        shim_log("create_system: key system %s not supported", keySystem);
        return nullptr;
    }
    load_widevine_once();
    static std::atomic<uint64_t> next_id{1};
    auto* sys = new OpenCDMSystemImpl();
    sys->keySystem = keySystem;
    sys->id = next_id.fetch_add(1);
    return reinterpret_cast<OpenCDMSystem*>(sys);
}

OpenCDMError opencdm_destruct_system(OpenCDMSystem* system) {
    shim_log("destruct_system(%p)", system);
    if (!system) return ERROR_INVALID_ARG;
    delete reinterpret_cast<OpenCDMSystemImpl*>(system);
    return ERROR_NONE;
}

bool opencdm_system_supports_server_certificate(OpenCDMSystem* system) {
    shim_log("system_supports_server_certificate(%p)", system);
    return true;
}

OpenCDMError opencdm_system_set_server_certificate(OpenCDMSystem* system,
                                                   uint8_t* cert,
                                                   uint32_t certLen) {
    shim_log("system_set_server_certificate(%p, %u bytes)", system, certLen);
    if (!system || !cert || !certLen) return ERROR_INVALID_ARG;
    return wv_set_service_certificate(cert, certLen) == 0 ? ERROR_NONE : ERROR_FAIL;
}

OpenCDMError opencdm_construct_session(OpenCDMSystem* system,
                                       const LicenseType licenseType,
                                       const char* initDataType,
                                       const uint8_t* initData,
                                       uint32_t initDataLength,
                                       const uint8_t* cdmData,
                                       uint32_t cdmDataLength,
                                       OpenCDMSessionCallbacks* callbacks,
                                       void* userData,
                                       OpenCDMSession** sessionOut) {
    shim_log("construct_session(sys=%p, lt=%d, idType=%s, idLen=%u, cdmLen=%u)",
             system, (int)licenseType, initDataType ? initDataType : "?",
             initDataLength, cdmDataLength);
    (void)cdmData;
    if (!system || !callbacks || !sessionOut) return ERROR_INVALID_ARG;
    *sessionOut = nullptr;
    if (!wv_available()) return ERROR_FAIL;

    auto* s = new OpenCDMSessionImpl();
    s->system_id    = reinterpret_cast<OpenCDMSystemImpl*>(system)->id;
    s->type         = licenseType;
    s->initDataType = (initDataType && *initDataType) ? initDataType : "cenc";
    if (initData && initDataLength) s->initData.assign(initData, initData + initDataLength);
    s->cb       = *callbacks;
    s->userData = userData;

    char sid[256];
    uint32_t sid_len = 0;
    int rc = wv_create_session(sid, sizeof sid, &sid_len, cdm_session_type(licenseType));
    shim_log("Cdm::createSession rc=%d", rc);
    if (rc == kNeedsDeviceCertificate) {
        if (app_assisted_provisioning()) return begin_app_provisioning(s, sessionOut);
        if (provision_device()) {
            rc = wv_create_session(sid, sizeof sid, &sid_len, cdm_session_type(licenseType));
            shim_log("Cdm::createSession after provisioning rc=%d", rc);
        }
    }
    if (rc != 0 || sid_len >= sizeof sid) {
        delete s;
        return ERROR_FAIL;
    }

    std::string id(sid, sid_len);
    {
        std::lock_guard<std::mutex> lk(g_reg_mtx);
        s->sessionId = id;
        s->open = true;
        g_sessions[id] = s;
    }

    /* The request itself comes back through on_cdm_event before this returns. */
    rc = wv_generate_request(id.data(), static_cast<uint32_t>(id.size()),
                             cdm_init_data_type(s->initDataType),
                             s->initData.data(), static_cast<uint32_t>(s->initData.size()));
    shim_log("Cdm::generateRequest rc=%d", rc);
    bool got_request;
    {
        std::lock_guard<std::mutex> lk(g_reg_mtx);
        got_request = s->messages != 0;
    }
    if (rc != 0 || !got_request) {
        session_release(s);
        return ERROR_FAIL;
    }

    *sessionOut = wrap(s);
    return ERROR_NONE;
}

OpenCDMSession* opencdm_get_system_session(OpenCDMSystem* system,
                                           const uint8_t* keyID,
                                           uint32_t keyIDLength,
                                           uint32_t timeoutMs) {
    shim_log("get_system_session(sys=%p, keyIDLen=%u, timeoutMs=%u)", system, keyIDLength, timeoutMs);
    if (!system || !keyID || !keyIDLength) return nullptr;
    std::string kid(reinterpret_cast<const char*>(keyID), keyIDLength);
    const uint64_t system_id = reinterpret_cast<OpenCDMSystemImpl*>(system)->id;

    OpenCDMSessionImpl* found = nullptr;
    auto find = [&]() {
        for (auto& kv : g_sessions) {
            if (kv.second->system_id == system_id && kv.second->keys.count(kid)) {
                found = kv.second;
                return true;
            }
        }
        return false;
    };
    std::unique_lock<std::mutex> lk(g_reg_mtx);
    if (!find() && timeoutMs)
        g_keys_cv.wait_for(lk, std::chrono::milliseconds(timeoutMs), find);
    if (!found) return nullptr;
    found->refcount++;
    return wrap(found);
}

OpenCDMError opencdm_destruct_session(OpenCDMSession* session) {
    shim_log("destruct_session(%p)", session);
    if (!session) return ERROR_INVALID_ARG;
    session_release(ref(session));
    return ERROR_NONE;
}

const char* opencdm_session_id(OpenCDMSession* session) {
    if (!session) return "";
    return ref(session)->sessionId.c_str();
}

OpenCDMError opencdm_session_update(OpenCDMSession* session,
                                    const uint8_t* response,
                                    uint32_t responseLength) {
    shim_log("session_update(%p, %u bytes)", session, responseLength);
    if (!session || !response) return ERROR_INVALID_ARG;
    auto* s = ref(session);

    std::string sid;
    bool open, awaiting;
    unsigned events_before;
    {
        std::lock_guard<std::mutex> lk(g_reg_mtx);
        sid           = s->sessionId;
        open          = s->open;
        awaiting      = s->awaiting_provisioning;
        events_before = s->events;
    }
    if (awaiting) return finish_app_provisioning(s, response, responseLength);
    if (!open) return ERROR_INVALID_SESSION;

    int rc = wv_update(sid.data(), static_cast<uint32_t>(sid.size()), response, responseLength);
    if (rc != 0) {
        char msg[64];
        std::snprintf(msg, sizeof msg, "Cdm::update failed rc=%d", rc);
        report_error(s, msg);
        return ERROR_FAIL;
    }

    /* WPE completes update() only on a keys_updated or challenge
     * notification; if the CDM raised neither, announce the statuses as
     * they stand. */
    bool quiet;
    {
        std::lock_guard<std::mutex> lk(g_reg_mtx);
        quiet = s->events == events_before;
    }
    if (quiet) publish_key_statuses(sid);
    return ERROR_NONE;
}

OpenCDMError opencdm_session_load(OpenCDMSession* session) {
    shim_log("session_load(%p)", session);
    if (!session) return ERROR_INVALID_ARG;
    /* Persistent sessions are not stored yet, so there is never one to
     * load. WPE 2.42.5 does not get here at all (it fails load() before
     * calling in, on a path that crashes it; see the README). For a caller
     * that does, this is the answer WPE maps to "no such session". */
    report_error(ref(session), "SessionNotFound");
    return ERROR_NONE;
}

OpenCDMError opencdm_session_close(OpenCDMSession* session) {
    shim_log("session_close(%p)", session);
    if (!session) return ERROR_INVALID_ARG;
    close_cdm_session(ref(session));
    return ERROR_NONE;
}

OpenCDMError opencdm_session_remove(OpenCDMSession* session) {
    shim_log("session_remove(%p)", session);
    if (!session) return ERROR_INVALID_ARG;
    auto* s = ref(session);
    if (s->type != Temporary) return ERROR_FAIL;  /* needs the release-message flow */
    {
        /* WPE reports every key as released once keys_updated arrives. */
        std::lock_guard<std::mutex> lk(g_reg_mtx);
        if (s->callbacks_live && s->cb.keys_updated_callback)
            s->cb.keys_updated_callback(wrap(s), s->userData);
    }
    close_cdm_session(s);
    return ERROR_NONE;
}

KeyStatus opencdm_session_status(OpenCDMSession* session,
                                 const uint8_t* keyID,
                                 uint32_t keyIDLength) {
    if (!session || !keyID) return InternalError;
    auto* s = ref(session);
    std::lock_guard<std::mutex> lk(g_reg_mtx);
    auto it = s->keys.find(std::string(reinterpret_cast<const char*>(keyID), keyIDLength));
    return it == s->keys.end() ? StatusPending : it->second;
}

OpenCDMError opencdm_gstreamer_session_decrypt(OpenCDMSession* session,
                                               GstBuffer* dataBuffer,
                                               GstBuffer* subsamplesBuffer,
                                               const uint32_t numSubsamples,
                                               GstBuffer* ivBuffer,
                                               GstBuffer* keyIDBuffer,
                                               uint32_t initWithLast15) {
    (void)initWithLast15;
    if (!session || !dataBuffer || !ivBuffer || !keyIDBuffer) return ERROR_INVALID_ARG;
    if (numSubsamples && !subsamplesBuffer) return ERROR_INVALID_ARG;
    auto* s = ref(session);
    std::string sid;
    {
        std::lock_guard<std::mutex> lk(g_reg_mtx);
        if (!s->open) return ERROR_INVALID_SESSION;
        sid = s->sessionId;
    }

    /* WPE leaves the demuxer's protection meta on the buffer for the
     * duration of this call; it carries what the arguments do not. */
    int scheme = 1;  /* AES-CTR */
    guint crypt_blocks = 0, skip_blocks = 0;
    if (GstProtectionMeta* meta = gst_buffer_get_protection_meta(dataBuffer)) {
        const char* mode = gst_structure_get_string(meta->info, "cipher-mode");
        if (mode && (!std::strcmp(mode, "cbcs") || !std::strcmp(mode, "cbc1"))) scheme = 2;
        gst_structure_get_uint(meta->info, "crypt_byte_block", &crypt_blocks);
        gst_structure_get_uint(meta->info, "skip_byte_block", &skip_blocks);
    }

    GstMapInfo data, iv, kid, subs;
    if (!gst_buffer_map(dataBuffer, &data, GST_MAP_READWRITE)) return ERROR_INVALID_DECRYPT_BUFFER;
    bool have_iv   = gst_buffer_map(ivBuffer, &iv, GST_MAP_READ);
    bool have_kid  = gst_buffer_map(keyIDBuffer, &kid, GST_MAP_READ);
    bool have_subs = numSubsamples && gst_buffer_map(subsamplesBuffer, &subs, GST_MAP_READ);

    OpenCDMError result = ERROR_INVALID_DECRYPT_BUFFER;
    std::vector<wv_subsample> subsamples;
    uint64_t described = 0;
    if (numSubsamples == 0) {
        subsamples.push_back({ 0, static_cast<uint32_t>(data.size) });
        described = data.size;
    } else if (have_subs && subs.size >= static_cast<uint64_t>(numSubsamples) * 6) {
        /* Per subsample: 16-bit clear length, 32-bit protected length, big-endian. */
        for (uint32_t i = 0; i < numSubsamples; i++) {
            const uint8_t* p = subs.data + i * 6;
            uint32_t clear     = (static_cast<uint32_t>(p[0]) << 8) | p[1];
            uint32_t protected_ = (static_cast<uint32_t>(p[2]) << 24) | (static_cast<uint32_t>(p[3]) << 16)
                                | (static_cast<uint32_t>(p[4]) << 8) | p[5];
            subsamples.push_back({ clear, protected_ });
            described += static_cast<uint64_t>(clear) + protected_;
        }
    }

    if (!data.size) {
        result = ERROR_NONE;  /* nothing to decrypt */
    } else if (have_iv && have_kid && (iv.size == 8 || iv.size == 16) && described == data.size) {
        /* An 8-byte CENC IV is the high half of the 16-byte counter block. */
        uint8_t iv16[16] = { 0 };
        std::memcpy(iv16, iv.data, iv.size);

        /* Decrypt to a scratch buffer: whether this OEMCrypto accepts the
         * output aliasing the input is not established. */
        std::vector<uint8_t> out(data.size);
        int rc = wv_decrypt(sid.data(), static_cast<uint32_t>(sid.size()),
                            kid.data, static_cast<uint32_t>(kid.size), iv16,
                            data.data, static_cast<uint32_t>(data.size),
                            subsamples.data(), static_cast<uint32_t>(subsamples.size()),
                            scheme, crypt_blocks, skip_blocks, out.data());
        if (rc == 0) {
            std::memcpy(data.data, out.data(), data.size);
            result = ERROR_NONE;
        } else {
            shim_log("Cdm::decrypt rc=%d (%zu bytes, %u subsample(s), scheme=%d)",
                     rc, static_cast<size_t>(data.size), numSubsamples, scheme);
            result = ERROR_FAIL;
        }
    } else {
        shim_log("decrypt: malformed sample (size=%zu, described=%llu, iv=%d, kid=%d)",
                 static_cast<size_t>(data.size), static_cast<unsigned long long>(described),
                 (int)have_iv, (int)have_kid);
    }

    if (have_subs) gst_buffer_unmap(subsamplesBuffer, &subs);
    if (have_kid)  gst_buffer_unmap(keyIDBuffer, &kid);
    if (have_iv)   gst_buffer_unmap(ivBuffer, &iv);
    gst_buffer_unmap(dataBuffer, &data);
    return result;
}

} /* extern "C" */

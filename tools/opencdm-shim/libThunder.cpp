/* libThunder.cpp — OpenCDM/Thunder shim that forwards to the stock
 * Widevine CDM 16.3/16.4 on the TV, built against WPE WebKit 2.42.5's
 * expected API (see open_cdm.h header comment).
 *
 * This file is the skeleton: it exposes every opencdm_* symbol WPE
 * references, holds the OpenCDMSystem / OpenCDMSession lifecycle,
 * reference counts sessions so the BoxPtr deleter stays safe, and
 * logs every entry point. The Widevine CDM is loaded lazily on the
 * first opencdm_create_system call. If Widevine load fails (missing
 * libs, wrong UUID, needs-provisioning), the shim still exposes the
 * surface — with Widevine wiring landing in a follow-up change once
 * the ABI is validated against a WPE build.
 */

#include "open_cdm.h"
#include "open_cdm_adapter.h"
#include "widevine_cdm.h"

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

/* ----------------------------------------------------------------- Logging */

namespace {

void shim_log(const char* fmt, ...) {
    static const char* env = getenv("THUNDER_SHIM_LOG");
    if (env && !*env) return;
    static FILE* fp = []() -> FILE* {
        const char* p = getenv("THUNDER_SHIM_LOG_FILE");
        return p ? fopen(p, "a") : stderr;
    }();
    std::va_list ap;
    va_start(ap, fmt);
    fprintf(fp, "[Thunder] ");
    vfprintf(fp, fmt, ap);
    fputc('\n', fp);
    fflush(fp);
    va_end(ap);
}

/* ----------------------------------------------------------- Widevine glue */

/* Per-call capture of the license challenge emitted synchronously by
 * Cdm::generateRequest via our IEventListener. Thread-local so parallel
 * sessions don't collide. */
struct PendingChallenge {
    bool                 valid = false;
    int                  msg_type = 0;
    std::vector<uint8_t> payload;
};
thread_local PendingChallenge tl_pending;

extern "C" void shim_on_wv_message(void* /*user*/,
                                   const char* /*sid*/, uint32_t /*sid_len*/,
                                   int msg_type,
                                   const uint8_t* msg, uint32_t msg_len) {
    tl_pending.valid    = true;
    tl_pending.msg_type = msg_type;
    tl_pending.payload.assign(msg, msg + msg_len);
}
extern "C" void shim_on_wv_keys_change(void* /*user*/,
                                       const char* /*sid*/, uint32_t /*sid_len*/,
                                       int /*has_new*/) {
    /* Routed per-session by opencdm_session_update after Cdm::update returns. */
}

void load_widevine_once() {
    static std::once_flag once;
    std::call_once(once, []() {
        /* Use TPV board copy first; it's 16.4 and had the TPN256E SoC tuning
         * selected via UUID. NVT copy (16.3) is the fallback. */
        const char* wvsrv = getenv("THUNDER_WVSRV_PATH");
        const char* cdm   = getenv("THUNDER_CDM_PATH");
        const char* uuid  = getenv("THUNDER_WV_UUID");
        const char* store = getenv("THUNDER_WV_STORAGE");
        if (!wvsrv) wvsrv = "/mtd_apexe/board/lib/libwvsrvapi.so";
        if (!cdm)   cdm   = "/mtd_apexe/board/lib/libwidevine_ce_cdm_shared.so";

        int rc = wv_global_init(wvsrv, cdm, uuid, store,
                                shim_on_wv_message,
                                shim_on_wv_keys_change,
                                nullptr);
        shim_log("widevine init rc=%d, available=%d", rc, (int)wv_available());
    });
}

/* -------------------------------------------------------- System / Session */

struct OpenCDMSystemImpl {
    std::string                            keySystem;
    std::mutex                             mtx;
    std::unordered_map<std::string, void*> sessions;  /* sessionId -> impl */
};

struct OpenCDMSessionImpl {
    OpenCDMSystemImpl*       system = nullptr;
    LicenseType              type = Temporary;
    std::string              initDataType;
    std::vector<uint8_t>     initData;
    std::vector<uint8_t>     cdmData;
    OpenCDMSessionCallbacks  cb{};
    void*                    userData = nullptr;
    std::string              sessionId;
    bool                     needs_provisioning = false;
    std::atomic<int>         refcount{1};
    std::mutex               mtx;
};

inline OpenCDMSystemImpl*  ref(OpenCDMSystem*  s) { return reinterpret_cast<OpenCDMSystemImpl*>(s);  }
inline OpenCDMSessionImpl* ref(OpenCDMSession* s) { return reinterpret_cast<OpenCDMSessionImpl*>(s); }
inline OpenCDMSystem*      wrap(OpenCDMSystemImpl*  s) { return reinterpret_cast<OpenCDMSystem*>(s);  }
inline OpenCDMSession*     wrap(OpenCDMSessionImpl* s) { return reinterpret_cast<OpenCDMSession*>(s); }

void session_retain(OpenCDMSessionImpl* s) { if (s) s->refcount.fetch_add(1, std::memory_order_relaxed); }
void session_release(OpenCDMSessionImpl* s) {
    if (!s) return;
    if (s->refcount.fetch_sub(1, std::memory_order_acq_rel) == 1) {
        if (s->system) {
            std::lock_guard<std::mutex> lk(s->system->mtx);
            s->system->sessions.erase(s->sessionId);
        }
        delete s;
    }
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
    load_widevine_once();  /* lazy; stays absent if TV libs missing */
    auto* sys = new OpenCDMSystemImpl();
    sys->keySystem = keySystem;
    return wrap(sys);
}

OpenCDMError opencdm_destruct_system(OpenCDMSystem* system) {
    shim_log("destruct_system(%p)", system);
    if (!system) return ERROR_INVALID_ARG;
    auto* s = ref(system);
    {
        std::lock_guard<std::mutex> lk(s->mtx);
        for (auto& kv : s->sessions)
            session_release(static_cast<OpenCDMSessionImpl*>(kv.second));
        s->sessions.clear();
    }
    delete s;
    return ERROR_NONE;
}

bool opencdm_system_supports_server_certificate(OpenCDMSystem* system) {
    shim_log("system_supports_server_certificate(%p)", system);
    /* Widevine CE CDM 16.x supports service certificates; shim claims yes. */
    (void)system;
    return true;
}

OpenCDMError opencdm_system_set_server_certificate(OpenCDMSystem* system,
                                                   uint8_t* cert,
                                                   uint32_t certLen) {
    shim_log("system_set_server_certificate(%p, %u bytes)", system, certLen);
    if (!system || !cert || !certLen) return ERROR_INVALID_ARG;
    /* TODO(M4.2): Cdm::setServiceCertificate(kAllServices, bytes). */
    return ERROR_NONE;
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
    if (!system || !callbacks || !sessionOut) return ERROR_INVALID_ARG;
    auto* sys = ref(system);

    auto* s = new OpenCDMSessionImpl();
    s->system    = sys;
    s->type      = licenseType;
    s->initDataType = initDataType ? initDataType : "cenc";
    s->initData.assign(initData, initData + initDataLength);
    if (cdmData && cdmDataLength) s->cdmData.assign(cdmData, cdmData + cdmDataLength);
    s->cb        = *callbacks;
    s->userData  = userData;

    /* Map OpenCDM LicenseType -> Widevine SessionType.
     * Design doc §4.2: Temporary->0, PersistentUsage->1, PersistentLicense->2. */
    int wv_sess_type = (licenseType == PersistentUsageRecord) ? 1
                     : (licenseType == PersistentLicense)     ? 2
                     : 0;
    int wv_init_type = 0;  /* default cenc */
    if (s->initDataType == "keyids") wv_init_type = 1;
    else if (s->initDataType == "webm") wv_init_type = 2;
    /* cbcs reuses cenc on Widevine */

    if (wv_available()) {
        char sid_buf[256]; uint32_t sid_len = 0;
        int rc = wv_create_session(sid_buf, sizeof sid_buf, &sid_len, wv_sess_type);
        shim_log("Cdm::createSession rc=%d len=%u", rc, sid_len);

        /* 101 = kNeedsDeviceCertificate (recoverable). Drive provisioning by
         * emitting an IndividualizationRequest message; the application layer
         * (WPE EME) must POST to the provisioning service and feed the response
         * back via opencdm_session_update, which we route to
         * handleProvisioningResponse (see §4.2 / design doc). */
        if (rc == 101 /* kNeedsDeviceCertificate */) {
            std::vector<uint8_t> req(16 * 1024);
            uint32_t req_len = 0;
            int gp = wv_get_provisioning_request(req.data(), req.size(), &req_len);
            shim_log("Cdm::getProvisioningRequest rc=%d len=%u", gp, req_len);
            if (gp != 0) { delete s; return ERROR_FAIL; }
            req.resize(req_len);

            /* Mark this session as provisioning-pending so session_update
             * routes to handleProvisioningResponse rather than Cdm::update. */
            s->needs_provisioning = true;
            s->sessionId          = "provisioning";

            {
                std::lock_guard<std::mutex> lk(sys->mtx);
                session_retain(s);
                sys->sessions[s->sessionId] = s;
            }

            /* Prefix "3:Type:" marks this as IndividualizationRequest per
             * WPE's ParsedResponseMessage parser. */
            if (s->cb.process_challenge_callback) {
                std::vector<uint8_t> msg;
                const char* prefix = "3:Type:";
                msg.insert(msg.end(), prefix, prefix + 7);
                msg.insert(msg.end(), req.begin(), req.end());
                s->cb.process_challenge_callback(wrap(s), s->userData,
                                                 s->initDataType.c_str(),
                                                 msg.data(),
                                                 static_cast<uint16_t>(msg.size()));
            }
            *sessionOut = wrap(s);
            return ERROR_NONE;
        }

        if (rc != 0) { delete s; return ERROR_FAIL; }
        s->sessionId.assign(sid_buf, sid_len);

        tl_pending = {};
        int gr = wv_generate_request(s->sessionId.c_str(),
                                     static_cast<uint32_t>(s->sessionId.size()),
                                     wv_init_type,
                                     s->initData.empty() ? nullptr : s->initData.data(),
                                     static_cast<uint32_t>(s->initData.size()));
        shim_log("Cdm::generateRequest rc=%d pending=%d payload=%zu",
                 gr, (int)tl_pending.valid, tl_pending.payload.size());
        if (gr != 0) { delete s; return ERROR_FAIL; }
    } else {
        /* Shim ran without Widevine libs (e.g., smoke in CI) — give WPE a
         * synthetic session so it can at least exercise the state machine. */
        s->sessionId = "stub-session-" + std::to_string(reinterpret_cast<uintptr_t>(s));
    }

    {
        std::lock_guard<std::mutex> lk(sys->mtx);
        session_retain(s);
        sys->sessions[s->sessionId] = s;
    }

    /* Forward the real challenge blob (or an empty one if no CDM) to WPE. */
    if (s->cb.process_challenge_callback) {
        if (tl_pending.valid) {
            s->cb.process_challenge_callback(wrap(s), s->userData,
                                             s->initDataType.c_str(),
                                             tl_pending.payload.data(),
                                             static_cast<uint16_t>(tl_pending.payload.size()));
        } else {
            s->cb.process_challenge_callback(wrap(s), s->userData,
                                             s->initDataType.c_str(),
                                             s->initData.empty() ? nullptr : s->initData.data(),
                                             static_cast<uint16_t>(s->initData.size()));
        }
    }
    tl_pending = {};

    *sessionOut = wrap(s);
    return ERROR_NONE;
}

OpenCDMSession* opencdm_get_system_session(OpenCDMSystem* system,
                                           const uint8_t* keyID,
                                           uint32_t keyIDLength,
                                           uint32_t timeoutMs) {
    shim_log("get_system_session(sys=%p, keyIDLen=%u, timeoutMs=%u)", system, keyIDLength, timeoutMs);
    if (!system) return nullptr;
    /* TODO(M4.2): iterate sys->sessions and find one whose Widevine
     * getKeyStatuses contains keyID. For now, return first session if any,
     * taking an extra reference so WPE's BoxPtr deleter stays safe. */
    auto* sys = ref(system);
    std::lock_guard<std::mutex> lk(sys->mtx);
    if (sys->sessions.empty()) return nullptr;
    auto* s = static_cast<OpenCDMSessionImpl*>(sys->sessions.begin()->second);
    session_retain(s);
    (void)keyID; (void)keyIDLength; (void)timeoutMs;
    return wrap(s);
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
    if (!session) return ERROR_INVALID_ARG;
    auto* s = ref(session);

    if (s->needs_provisioning) {
        int hp = wv_handle_provisioning_response(response, responseLength);
        shim_log("Cdm::handleProvisioningResponse rc=%d", hp);
        if (hp != 0) {
            if (s->cb.error_message_callback)
                s->cb.error_message_callback(wrap(s), s->userData, "provisioning failed");
            return ERROR_FAIL;
        }
        /* Provisioned. Restart the session for real now. */
        s->needs_provisioning = false;
        char sid_buf[256]; uint32_t sid_len = 0;
        int cs = wv_create_session(sid_buf, sizeof sid_buf, &sid_len,
                                   s->type == PersistentUsageRecord ? 1
                                 : s->type == PersistentLicense     ? 2 : 0);
        shim_log("retry Cdm::createSession rc=%d len=%u", cs, sid_len);
        if (cs != 0) return ERROR_FAIL;

        /* Move the session from the "provisioning" key to its real sid. */
        {
            std::lock_guard<std::mutex> lk(s->system->mtx);
            s->system->sessions.erase(s->sessionId);
            s->sessionId.assign(sid_buf, sid_len);
            s->system->sessions[s->sessionId] = s;
        }

        tl_pending = {};
        int wv_init_type = (s->initDataType == "keyids") ? 1
                         : (s->initDataType == "webm")   ? 2 : 0;
        int gr = wv_generate_request(s->sessionId.c_str(),
                                     static_cast<uint32_t>(s->sessionId.size()),
                                     wv_init_type,
                                     s->initData.empty() ? nullptr : s->initData.data(),
                                     static_cast<uint32_t>(s->initData.size()));
        shim_log("post-provision Cdm::generateRequest rc=%d pending=%d payload=%zu",
                 gr, (int)tl_pending.valid, tl_pending.payload.size());
        if (gr == 0 && tl_pending.valid && s->cb.process_challenge_callback) {
            s->cb.process_challenge_callback(wrap(s), s->userData,
                                             s->initDataType.c_str(),
                                             tl_pending.payload.data(),
                                             static_cast<uint16_t>(tl_pending.payload.size()));
        }
        tl_pending = {};
        return (gr == 0) ? ERROR_NONE : ERROR_FAIL;
    }

    /* Normal license-response path. */
    if (wv_available() && !s->sessionId.empty()) {
        int rc = wv_update(s->sessionId.c_str(),
                           static_cast<uint32_t>(s->sessionId.size()),
                           response, responseLength);
        if (rc != 0) {
            if (s->cb.error_message_callback) {
                char msg[64];
                std::snprintf(msg, sizeof msg, "Cdm::update failed rc=%d", rc);
                s->cb.error_message_callback(wrap(s), s->userData, msg);
            }
            return ERROR_FAIL;
        }
        /* onKeyStatusesChange may have fired from the CDM during update; WPE's
         * ParsedResponseMessage in CDMProxyThunder listens for keys_updated.
         * We also expose one synthetic keys_updated so the state machine
         * progresses even if the CDM doesn't post one. */
    }
    if (s->cb.keys_updated_callback)
        s->cb.keys_updated_callback(wrap(s), s->userData);
    return ERROR_NONE;
}

OpenCDMError opencdm_session_load(OpenCDMSession* session) {
    shim_log("session_load(%p)", session);
    return session ? ERROR_NONE : ERROR_INVALID_ARG;
}

OpenCDMError opencdm_session_close(OpenCDMSession* session) {
    shim_log("session_close(%p)", session);
    if (!session) return ERROR_INVALID_ARG;
    auto* s = ref(session);
    if (wv_available() && !s->sessionId.empty() && !s->needs_provisioning) {
        (void)wv_close_session(s->sessionId.c_str(),
                               static_cast<uint32_t>(s->sessionId.size()));
    }
    return ERROR_NONE;
}

OpenCDMError opencdm_session_remove(OpenCDMSession* session) {
    shim_log("session_remove(%p)", session);
    return session ? ERROR_NONE : ERROR_INVALID_ARG;
}

KeyStatus opencdm_session_status(OpenCDMSession* session,
                                 const uint8_t* keyID,
                                 uint32_t keyIDLength) {
    shim_log("session_status(%p, keyIDLen=%u)", session, keyIDLength);
    (void)keyID;
    if (!session) return InternalError;
    /* TODO(M4.2): Cdm::getKeyStatuses lookup. Pending for now so WPE keeps
     * waiting instead of giving up. */
    return StatusPending;
}

OpenCDMError opencdm_gstreamer_session_decrypt(OpenCDMSession* session,
                                               GstBuffer* dataBuffer,
                                               GstBuffer* subsamplesBuffer,
                                               const uint32_t numSubsamples,
                                               GstBuffer* ivBuffer,
                                               GstBuffer* keyIDBuffer,
                                               uint32_t initWithLast15) {
    shim_log("gst_session_decrypt(s=%p, buf=%p, sub=%p, n=%u, iv=%p, kid=%p, last15=%u)",
             session, dataBuffer, subsamplesBuffer, numSubsamples, ivBuffer, keyIDBuffer, initWithLast15);
    /* TODO(M4.2): map buffers, build Widevine DecryptionBatch, call Cdm::decrypt. */
    return ERROR_FAIL;
}

} /* extern "C" */

/* open_cdm.h — OpenCDM / Thunder C API expected by WPE WebKit 2.42.5.
 *
 * Shim for TPN256E: WPE WebKit ENABLE_ENCRYPTED_MEDIA + ENABLE_THUNDER build
 * expects a libThunder.so that exports these symbols. The real Thunder stack
 * is not present on this TV; this shim forwards opencdm_* calls to the stock
 * Widevine CE CDM 16.3/16.4 TA via the M1-proven recipe.
 *
 * Minimum surface derived from WPE 2.42.5 source: CDMThunder.{h,cpp},
 * CDMProxyThunder.{h,cpp}, WebKitThunderDecryptorGStreamer.cpp,
 * CDMOpenCDMTypes.h.
 *
 * All enums/functions are at GLOBAL C scope on purpose — WPE does
 *   using ThunderKeyStatus = ::KeyStatus;
 *   using ThunderLicenseType = ::LicenseType;
 * so these names must resolve at translation-unit scope with these spellings.
 */

#ifndef OPEN_CDM_H
#define OPEN_CDM_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum OpenCDMError {
    ERROR_NONE = 0,
    ERROR_INVALID_ACCESSOR = 0x80000001,
    ERROR_KEYSYSTEM_NOT_SUPPORTED = 0x80000002,
    ERROR_INVALID_SESSION = 0x80000003,
    ERROR_INVALID_DECRYPT_BUFFER = 0x80000004,
    ERROR_OUT_OF_MEMORY = 0x80000005,
    ERROR_FAIL = 0x80004005,
    ERROR_INVALID_ARG = 0x80000006,
    ERROR_SERVER_INTERNAL_ERROR = 0x80000007,
    ERROR_SERVER_INVALID_MESSAGE = 0x80000008,
    ERROR_SERVER_SERVICE_SPECIFIC = 0x80000009
} OpenCDMError;

typedef enum LicenseType {
    Temporary = 0,
    PersistentUsageRecord = 1,
    PersistentLicense = 2
} LicenseType;

typedef enum KeyStatus {
    Usable = 0,
    Expired = 1,
    Released = 2,
    OutputRestricted = 3,
    OutputDownscaled = 4,
    StatusPending = 5,
    InternalError = 6,
    HWError = 7
} KeyStatus;

typedef struct OpenCDMSystem  OpenCDMSystem;
typedef struct OpenCDMSession OpenCDMSession;

typedef struct OpenCDMSessionCallbacks {
    void (*process_challenge_callback)(OpenCDMSession* session,
                                       void* userData,
                                       const char initDataType[],
                                       const uint8_t challenge[],
                                       const uint16_t challengeLength);
    void (*key_update_callback)(OpenCDMSession* session,
                                void* userData,
                                const uint8_t keyIDData[],
                                const uint8_t keyIDLength);
    void (*keys_updated_callback)(const OpenCDMSession* session,
                                  void* userData);
    void (*error_message_callback)(OpenCDMSession* session,
                                   void* userData,
                                   const char message[]);
} OpenCDMSessionCallbacks;

/* System ------------------------------------------------------------------ */
OpenCDMError opencdm_is_type_supported(const char* keySystem,
                                       const char* mimeType);

OpenCDMSystem* opencdm_create_system(const char* keySystem);

OpenCDMError opencdm_destruct_system(OpenCDMSystem* system);

bool opencdm_system_supports_server_certificate(OpenCDMSystem* system);

OpenCDMError opencdm_system_set_server_certificate(OpenCDMSystem* system,
                                                   uint8_t* serverCertificate,
                                                   uint32_t serverCertificateLength);

/* Session ----------------------------------------------------------------- */
OpenCDMError opencdm_construct_session(OpenCDMSystem* system,
                                       const LicenseType licenseType,
                                       const char* initDataType,
                                       const uint8_t* initData,
                                       uint32_t initDataLength,
                                       const uint8_t* cdmData,
                                       uint32_t cdmDataLength,
                                       OpenCDMSessionCallbacks* callbacks,
                                       void* userData,
                                       OpenCDMSession** session);

OpenCDMSession* opencdm_get_system_session(OpenCDMSystem* system,
                                           const uint8_t* keyID,
                                           uint32_t keyIDLength,
                                           uint32_t timeoutMs);

OpenCDMError opencdm_destruct_session(OpenCDMSession* session);

const char* opencdm_session_id(OpenCDMSession* session);

OpenCDMError opencdm_session_update(OpenCDMSession* session,
                                    const uint8_t* response,
                                    uint32_t responseLength);

OpenCDMError opencdm_session_load(OpenCDMSession* session);

OpenCDMError opencdm_session_close(OpenCDMSession* session);

OpenCDMError opencdm_session_remove(OpenCDMSession* session);

KeyStatus opencdm_session_status(OpenCDMSession* session,
                                 const uint8_t* keyID,
                                 uint32_t keyIDLength);

#ifdef __cplusplus
}
#endif

#endif /* OPEN_CDM_H */

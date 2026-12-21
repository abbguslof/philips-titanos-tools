/* widevine_cdm.h — pure-C surface the libThunder.cpp shim calls to talk to
 * the stock Widevine CE CDM. Implementation lives in widevine_cdm.cpp. */

#ifndef WIDEVINE_CDM_H
#define WIDEVINE_CDM_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*wv_on_message_cb)(void* user,
                                 const char* sid, uint32_t sid_len,
                                 int msg_type,
                                 const uint8_t* msg, uint32_t msg_len);
typedef void (*wv_on_keys_change_cb)(void* user,
                                     const char* sid, uint32_t sid_len,
                                     int has_new);

/* Loads libwvsrvapi + libwidevine_ce_cdm_shared, sets TA UUID, calls
 * Cdm::initialize + Cdm::create. Returns 0 on success; nonzero otherwise.
 * NULLs for wvsrv_path / cdm_path / uuid_hex / storage_dir pick sane
 * defaults for the TPN256E. Idempotent. */
int  wv_global_init(const char* wvsrv_path,
                    const char* cdm_path,
                    const char* uuid_hex,
                    const char* storage_dir,
                    wv_on_message_cb on_msg,
                    wv_on_keys_change_cb on_ksc,
                    void* user);

/* Cdm::createSession via vtable slot 18. */
int  wv_create_session(char* out_sid, uint32_t out_cap, uint32_t* out_len,
                       int session_type);

/* Cdm::generateRequest via vtable slot 19. */
int  wv_generate_request(const char* sid, uint32_t sid_len,
                         int init_data_type,
                         const uint8_t* pssh, uint32_t pssh_len);

/* Cdm::isProvisioned via vtable slot 9. */
bool wv_is_provisioned(void);

/* Cdm::getProvisioningRequest via vtable slot 10. Returns 0 on success and
 * copies up to buf_cap bytes of the request blob into buf; out_len is set
 * to the full payload size. */
int  wv_get_provisioning_request(uint8_t* buf, uint32_t buf_cap, uint32_t* out_len);

/* Cdm::handleProvisioningResponse via vtable slot 11. */
int  wv_handle_provisioning_response(const uint8_t* resp, uint32_t resp_len);

/* Cdm::update via vtable slot 21. */
int  wv_update(const char* sid, uint32_t sid_len,
               const uint8_t* resp, uint32_t resp_len);

/* Cdm::getKeyStatuses via vtable slot 24. Fills up to buf_cap bytes of a
 * packed `(keyID_len u8 | keyID | KeyStatus u8)` sequence; out_len is the
 * FULL packed size needed. */
int  wv_get_key_statuses(const char* sid, uint32_t sid_len,
                         uint8_t* buf, uint32_t buf_cap, uint32_t* out_len);

/* Cdm::close via vtable slot 27. */
int  wv_close_session(const char* sid, uint32_t sid_len);

void wv_global_shutdown(void);

bool wv_available(void);

#ifdef __cplusplus
}
#endif

#endif /* WIDEVINE_CDM_H */

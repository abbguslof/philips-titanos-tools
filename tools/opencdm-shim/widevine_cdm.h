/* widevine_cdm.h — pure-C surface the libThunder.cpp shim calls to talk to
 * the stock Widevine CE CDM. Implementation lives in widevine_cdm.cpp.
 *
 * Every function returning int returns the CDM's own Status value
 * (0 = success, 101 = needs device certificate, ...) or -1 when the CDM is
 * not loaded. */

#ifndef WIDEVINE_CDM_H
#define WIDEVINE_CDM_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    WV_EV_MESSAGE         = 0,  /* license request / renewal / release */
    WV_EV_KEYS_CHANGE     = 1,
    WV_EV_REMOVE_COMPLETE = 2,
} wv_event_kind;

typedef struct {
    wv_event_kind  kind;
    const char*    sid;
    uint32_t       sid_len;
    int            msg_type;        /* MESSAGE: 0 request, 1 renewal, 2 release */
    const uint8_t* msg;
    uint32_t       msg_len;
    int            has_new_usable;  /* KEYS_CHANGE */
} wv_event;

/* Receives the events a CDM call raised. Called after that call has returned
 * and the wrapper lock is released, on the thread that made the call, so the
 * sink may call back into wv_* functions. */
typedef void (*wv_event_sink)(void* user, const wv_event* ev);

typedef void (*wv_key_status_cb)(void* user,
                                 const uint8_t* key_id, uint32_t key_id_len,
                                 int status /* 0 usable, 1 expired, 2 output
                                               restricted, 3 pending,
                                               4 internal error, 5 released */);

/* Loads libwvsrvapi + libwidevine_ce_cdm_shared, sets TA UUID, calls
 * Cdm::initialize + Cdm::create. Returns 0 on success; nonzero otherwise.
 * NULLs for wvsrv_path / cdm_path / uuid_hex / storage_dir pick sane
 * defaults for the TPN256E. Idempotent. */
int  wv_global_init(const char* wvsrv_path,
                    const char* cdm_path,
                    const char* uuid_hex,
                    const char* storage_dir,
                    wv_event_sink sink,
                    void* user);

/* session_type: 0 temporary, 1 persistent license, 2 persistent usage record. */
int  wv_create_session(char* out_sid, uint32_t out_cap, uint32_t* out_len,
                       int session_type);

/* init_data_type: 0 cenc, 1 keyids, 2 webm. The request itself arrives as a
 * WV_EV_MESSAGE event before this function returns. */
int  wv_generate_request(const char* sid, uint32_t sid_len,
                         int init_data_type,
                         const uint8_t* init_data, uint32_t init_data_len);

int  wv_update(const char* sid, uint32_t sid_len,
               const uint8_t* resp, uint32_t resp_len);

/* *generation (optional) receives a number that grows with every read, so a
 * caller racing another thread can tell which of two reads is the newer. */
int  wv_get_key_statuses(const char* sid, uint32_t sid_len,
                         wv_key_status_cb cb, void* user,
                         uint64_t* generation);

typedef struct {
    uint32_t clear_bytes;      /* copied as they are */
    uint32_t protected_bytes;  /* follow the clear bytes */
} wv_subsample;

/* Decrypts one sample into out, which must hold data_len bytes of ordinary
 * memory. iv is 16 bytes. scheme: 1 AES-CTR ("cenc"), 2 AES-CBC ("cbcs");
 * crypt/skip are the cbcs block pattern, 0/0 for none. The subsample sizes
 * must add up to data_len. */
int  wv_decrypt(const char* sid, uint32_t sid_len,
                const uint8_t* key_id, uint32_t key_id_len,
                const uint8_t* iv,
                const uint8_t* data, uint32_t data_len,
                const wv_subsample* subsamples, uint32_t subsample_count,
                int scheme, uint32_t crypt_blocks, uint32_t skip_blocks,
                uint8_t* out);

int  wv_close_session(const char* sid, uint32_t sid_len);

bool wv_is_provisioned(void);

/* Copies up to buf_cap bytes of the request into buf; out_len receives the
 * full request size. */
int  wv_get_provisioning_request(uint8_t* buf, uint32_t buf_cap, uint32_t* out_len);

int  wv_handle_provisioning_response(const uint8_t* resp, uint32_t resp_len);

/* Copies the provisioning endpoint the loaded CDM was built with into buf
 * (NUL-terminated). Returns 0 on success, -1 if none was found. */
int  wv_default_provisioning_url(char* buf, uint32_t buf_cap);

/* Installs a service certificate for the licensing service only. */
int  wv_set_service_certificate(const uint8_t* cert, uint32_t cert_len);

void wv_global_shutdown(void);

bool wv_available(void);

#ifdef __cplusplus
}
#endif

#endif /* WIDEVINE_CDM_H */

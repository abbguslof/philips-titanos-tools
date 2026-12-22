/* test_shim.cpp — standalone driver for the OpenCDM shim, without WPE or
 * GStreamer in the picture. Run it on the TV with the Widevine libraries
 * reachable through LD_LIBRARY_PATH.
 *
 * On a storage directory that has no device certificate yet, step [4]
 * provisions the device against the provisioning service (one HTTPS POST)
 * unless THUNDER_WV_PROVISION=app is set.
 *
 * It prints the shape of each message only; the payloads identify the device.
 */

#include "open_cdm.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

static void on_process_challenge(OpenCDMSession*, void*, const char[],
                                 const uint8_t challenge[], const uint16_t len) {
    /* "<digit>:Type:" prefix: 0 request, 1 renewal, 2 release, 3 individualization. */
    bool typed = len >= 7 && std::memcmp(challenge + 1, ":Type:", 6) == 0;
    std::printf("  [cb] process_challenge type=%c payload=%u bytes\n",
                typed ? challenge[0] : '?', (unsigned)(typed ? len - 7 : len));
}
static void on_key_update(OpenCDMSession*, void*, const uint8_t[], const uint8_t klen) {
    std::printf("  [cb] key_update key id of %u bytes\n", (unsigned)klen);
}
static void on_keys_updated(const OpenCDMSession*, void*) {
    std::printf("  [cb] keys_updated\n");
}
static void on_error(OpenCDMSession*, void*, const char msg[]) {
    std::printf("  [cb] error: %s\n", msg ? msg : "?");
}

int main() {
    setbuf(stdout, nullptr);
    std::printf("=== OpenCDM shim smoke ===\n");

    std::printf("[1] is_type_supported(com.widevine.alpha) = %d (0 = supported)\n",
                (int)opencdm_is_type_supported("com.widevine.alpha", "video/mp4"));
    std::printf("[1] is_type_supported(com.microsoft.playready) = 0x%x\n",
                (unsigned)opencdm_is_type_supported("com.microsoft.playready", "video/mp4"));

    OpenCDMSystem* sys = opencdm_create_system("com.widevine.alpha");
    std::printf("[2] create_system = %p\n", (void*)sys);
    if (!sys) return 1;

    uint8_t bogus_cert[] = "not a service certificate";
    std::printf("[3] set_server_certificate(garbage) = 0x%x (expect failure)\n",
                (unsigned)opencdm_system_set_server_certificate(sys, bogus_cert, sizeof bogus_cert));

    /* A well-formed Widevine PSSH box carrying one made-up key id. */
    const uint8_t init_data[] = {
        0x00, 0x00, 0x00, 0x32, 'p', 's', 's', 'h', 0x00, 0x00, 0x00, 0x00,
        0xED, 0xEF, 0x8B, 0xA9, 0x79, 0xD6, 0x4A, 0xCE,
        0xA3, 0xC8, 0x27, 0xDC, 0xD5, 0x1D, 0x21, 0xED,
        0x00, 0x00, 0x00, 0x12,
        0x12, 0x10,
        0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC, 0xDE, 0xF0,
        0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88
    };
    OpenCDMSessionCallbacks cb{};
    cb.process_challenge_callback = on_process_challenge;
    cb.key_update_callback        = on_key_update;
    cb.keys_updated_callback      = on_keys_updated;
    cb.error_message_callback     = on_error;

    OpenCDMSession* sess = nullptr;
    OpenCDMError r = opencdm_construct_session(sys, Temporary, "cenc",
                                               init_data, sizeof init_data,
                                               nullptr, 0, &cb, nullptr, &sess);
    std::printf("[4] construct_session rc=0x%x sess=%p\n", (unsigned)r, (void*)sess);
    if (!sess) {
        opencdm_destruct_system(sys);
        std::printf("=== no session; stopping ===\n");
        return 2;
    }
    std::printf("[5] session_id is %zu chars\n", std::strlen(opencdm_session_id(sess)));

    const uint8_t resp[] = "not a licence";
    std::printf("[6] session_update(garbage) = 0x%x (expect failure)\n",
                (unsigned)opencdm_session_update(sess, resp, sizeof resp));

    const uint8_t* kid = init_data + 34;
    std::printf("[7] session_status = %d (5 = pending: no licence loaded)\n",
                (int)opencdm_session_status(sess, kid, 16));

    OpenCDMSession* lookup = opencdm_get_system_session(sys, kid, 16, 100);
    std::printf("[8] get_system_session -> %p (expect null: no key loaded)\n", (void*)lookup);
    if (lookup) opencdm_destruct_session(lookup);

    std::printf("[9] session_close = 0x%x\n", (unsigned)opencdm_session_close(sess));
    std::printf("[9] destruct_session = 0x%x\n", (unsigned)opencdm_destruct_session(sess));
    std::printf("[10] destruct_system = 0x%x\n", (unsigned)opencdm_destruct_system(sys));

    std::printf("=== done ===\n");
    return 0;
}

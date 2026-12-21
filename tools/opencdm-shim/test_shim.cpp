/* test_shim.cpp — standalone driver for the OpenCDM/Thunder shim.
 *
 * Exercises the whole opencdm_* surface WITHOUT WPE or GStreamer being in
 * the picture. Runs on the TV via setns-wrap into the bind-mounted overlay
 * (or just directly if the Widevine libs are reachable via LD_LIBRARY_PATH).
 *
 * Expected first-pass output (skeleton, no real Widevine wiring yet):
 *   is_type_supported(com.widevine.alpha) = 0
 *   create_system -> non-null
 *   construct_session -> ERROR_NONE; process_challenge fired with len=NN
 *   session_update -> ERROR_NONE; keys_updated fired
 *   session_status -> StatusPending (expected until real CDM wires up)
 *   destruct_session + destruct_system cleanup
 */

#include "open_cdm.h"

#include <cstdio>
#include <cstdint>
#include <cstring>

static void on_process_challenge(OpenCDMSession* s, void* u, const char idt[],
                                 const uint8_t ch[], const uint16_t len) {
    (void)s; (void)u; (void)ch;
    std::printf("  [cb] process_challenge idt=%s len=%u\n", idt, (unsigned)len);
}
static void on_key_update(OpenCDMSession* s, void* u, const uint8_t kid[], const uint8_t klen) {
    (void)s; (void)u; (void)kid;
    std::printf("  [cb] key_update len=%u\n", (unsigned)klen);
}
static void on_keys_updated(const OpenCDMSession* s, void* u) {
    (void)s; (void)u;
    std::printf("  [cb] keys_updated\n");
}
static void on_error(OpenCDMSession* s, void* u, const char msg[]) {
    (void)s; (void)u;
    std::printf("  [cb] error: %s\n", msg ? msg : "?");
}

int main() {
    setbuf(stdout, nullptr);
    std::printf("=== OpenCDM/Thunder shim smoke ===\n");

    std::printf("[1] is_type_supported(com.widevine.alpha) = %d\n",
                (int)opencdm_is_type_supported("com.widevine.alpha", "video/mp4"));
    std::printf("[1] is_type_supported(com.playready.something) = 0x%x\n",
                (unsigned)opencdm_is_type_supported("com.playready.something", "video/mp4"));

    OpenCDMSystem* sys = opencdm_create_system("com.widevine.alpha");
    std::printf("[2] create_system = %p\n", (void*)sys);
    if (!sys) return 1;

    std::printf("[3] supports_server_certificate = %d\n",
                (int)opencdm_system_supports_server_certificate(sys));

    /* A minimal, bogus PSSH blob just to exercise the data path. */
    const uint8_t init_data[] = {
        0x00, 0x00, 0x00, 0x20, 'p', 's', 's', 'h', 0x00, 0x00, 0x00, 0x00,
        0xED, 0xEF, 0x8B, 0xA9, 0x79, 0xD6, 0x4A, 0xCE,
        0xA3, 0xC8, 0x27, 0xDC, 0xD5, 0x1D, 0x21, 0xED,
        0x00, 0x00, 0x00, 0x00
    };
    OpenCDMSessionCallbacks cb{};
    cb.process_challenge_callback = on_process_challenge;
    cb.key_update_callback        = on_key_update;
    cb.keys_updated_callback      = on_keys_updated;
    cb.error_message_callback     = on_error;

    OpenCDMSession* sess = nullptr;
    auto r = opencdm_construct_session(sys, Temporary, "cenc",
                                       init_data, sizeof init_data,
                                       nullptr, 0,
                                       &cb, (void*)0x1234, &sess);
    std::printf("[4] construct_session rc=%d sess=%p\n", (int)r, (void*)sess);

    std::printf("[5] session_id = \"%s\"\n", opencdm_session_id(sess));

    /* Fake license-server response — real one would be a protobuf blob. */
    const uint8_t resp[] = "LICENSE_RESPONSE_PLACEHOLDER";
    std::printf("[6] session_update rc=%d\n",
                (int)opencdm_session_update(sess, resp, sizeof resp));

    const uint8_t kid[] = { 0xED, 0xEF, 0x8B, 0xA9, 0x79, 0xD6, 0x4A, 0xCE,
                            0xA3, 0xC8, 0x27, 0xDC, 0xD5, 0x1D, 0x21, 0xED };
    std::printf("[7] session_status = %d (0=Usable, 5=StatusPending)\n",
                (int)opencdm_session_status(sess, kid, sizeof kid));

    OpenCDMSession* lookup = opencdm_get_system_session(sys, kid, sizeof kid, 100);
    std::printf("[8] get_system_session -> %p (expect same pointer)\n", (void*)lookup);

    std::printf("[9] destruct_session (looked-up alias) = %d\n",
                (int)opencdm_destruct_session(lookup));
    std::printf("[9] destruct_session (owner) = %d\n",
                (int)opencdm_destruct_session(sess));

    std::printf("[10] destruct_system = %d\n",
                (int)opencdm_destruct_system(sys));

    std::printf("=== done ===\n");
    return 0;
}

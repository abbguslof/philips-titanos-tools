/* Host tests for the remote-control input path (input/namkeys.c, input/titan-keymap.c).
 *
 * namkeys is driven through a fake libnam (test/fake-libnam.c) that stores the
 * callbacks LIBNAM_APP_Register receives and calls them from its own thread,
 * as the real libnam's worker thread does after NAMAppServer::onTransact.
 *
 * Usage: test-input /absolute/path/to/fake-libnam.so
 */
#define _GNU_SOURCE
#include "../input/namkeys.h"
#include "../input/titan-keymap.h"
#include <wpe/wpe.h>
#include <dlfcn.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>

static int g_failures;
#define CHECK(cond, ...) do { if (!(cond)) { g_failures++;                       \
        fprintf(stderr, "FAIL %s:%d: %s: ", __func__, __LINE__, #cond);          \
        fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

/* DirectFB 1.7.7 DFBWindowEvent on 32-bit ARM: 84 bytes, the size nbrowser's
 * EN_LIBNAM_MCMD_SEND_KEY handler copies. */
static void make_window_event(uint8_t ev[84], uint32_t type, uint32_t symbol, uint32_t id,
                              int32_t code, uint32_t modifiers, uint32_t sec, uint32_t usec)
{
    memset(ev, 0, 84);
    uint32_t clazz = 2; /* DFEC_WINDOW */
    memcpy(ev + 0, &clazz, 4);
    memcpy(ev + 4, &type, 4);
    memcpy(ev + 44, &code, 4);
    memcpy(ev + 48, &id, 4);
    memcpy(ev + 52, &symbol, 4);
    memcpy(ev + 56, &modifiers, 4);
    memcpy(ev + 72, &sec, 4);
    memcpy(ev + 76, &usec, 4);
}

#define DWET_KEYDOWN 0x100u
#define DWET_KEYUP 0x200u

static void test_decode_key_down_and_up(void)
{
    uint8_t ev[84];
    struct namkeys_event out;
    make_window_event(ev, DWET_KEYDOWN, 0xF000, 0xF600, 105, 0, 12, 345000);
    CHECK(namkeys_decode(NAMKEYS_CMD_SEND_KEY, ev, &out), "key down not decoded");
    CHECK(out.type == NAMKEYS_KEY && out.pressed, "type %d pressed %d", out.type, out.pressed);
    CHECK(out.key_symbol == 0xF000 && out.key_id == 0xF600 && out.key_code == 105,
          "symbol %#x id %#x code %d", out.key_symbol, out.key_id, out.key_code);
    CHECK(out.time_ms == 12345, "time %u", out.time_ms);

    make_window_event(ev, DWET_KEYUP, 0xF000, 0xF600, 105, 0, 12, 400000);
    CHECK(namkeys_decode(NAMKEYS_CMD_SEND_KEY, ev, &out) && out.type == NAMKEYS_KEY && !out.pressed,
          "key up not decoded");
}

static void test_decode_ignores_non_key_window_events(void)
{
    uint8_t ev[84];
    struct namkeys_event out;
    make_window_event(ev, 0x4 /* DWET_GOTFOCUS */, 0, 0, 0, 0, 0, 0);
    CHECK(!namkeys_decode(NAMKEYS_CMD_SEND_KEY, ev, &out), "a focus event became a key");
}

static void test_decode_state_changes(void)
{
    /* ST_LIBNAM_MCMD_SET_STATE {u32 state, u32 argvlen, char argv[]} */
    uint8_t payload[16] = { 0 };
    struct namkeys_event out;
    const uint32_t states[] = { NAMKEYS_STATE_FOREGROUND, NAMKEYS_STATE_BACKGROUND, NAMKEYS_STATE_KILL,
                                NAMKEYS_STATE_PAUSE };
    for (size_t i = 0; i < sizeof states / sizeof states[0]; i++) {
        memcpy(payload, &states[i], 4);
        CHECK(namkeys_decode(NAMKEYS_CMD_SET_STATE, payload, &out), "state %u not decoded", states[i]);
        CHECK(out.type == NAMKEYS_STATE && out.state == states[i], "type %d state %u", out.type, out.state);
    }
    CHECK(namkeys_decode(NAMKEYS_CMD_CONTROL_APP_SUSPEND, payload, &out) && out.type == NAMKEYS_SUSPEND,
          "suspend");
    CHECK(namkeys_decode(NAMKEYS_CMD_CONTROL_APP_RESUME, payload, &out) && out.type == NAMKEYS_RESUME,
          "resume");
}

static void test_decode_keeps_unknown_commands_raw(void)
{
    uint8_t payload[40];
    for (int i = 0; i < 40; i++)
        payload[i] = (uint8_t)i;
    struct namkeys_event out;
    CHECK(namkeys_decode(NAMKEYS_CMD_SEND_KEY_NON_DFB, payload, &out), "non-DFB key dropped");
    CHECK(out.type == NAMKEYS_OTHER && out.command == NAMKEYS_CMD_SEND_KEY_NON_DFB, "type %d", out.type);
    CHECK(out.raw[0] == 0 && out.raw[31] == 31, "raw bytes not kept");
    CHECK(namkeys_decode(0x12345678, payload, &out) && out.type == NAMKEYS_OTHER, "unknown command dropped");
    CHECK(!namkeys_decode(NAMKEYS_CMD_SEND_KEY, NULL, &out), "NULL payload accepted");
}

static void test_keymap_matches_the_remote(void)
{
    /* Symbols from libdev.so's gstaDEV_TPVPhilipsRC6_Key_To_custom_map. */
    static const struct { uint32_t symbol; uint32_t keysym; const char *name; } cases[] = {
        { 0xF000, WPE_KEY_Left, "LEFT" },
        { 0xF001, WPE_KEY_Right, "RIGHT" },
        { 0xF002, WPE_KEY_Up, "UP" },
        { 0xF003, WPE_KEY_Down, "DOWN" },
        { 0xF00B, WPE_KEY_Return, "OK" },
        { 0xF048, WPE_KEY_Back, "RETURN" },
        { 0xF062, WPE_KEY_Escape, "EXIT" },
        { 0xF012, WPE_KEY_HomePage, "HOME" }, /* "go home" (BrowserHome), not scroll-to-top */
        { 0x0030, WPE_KEY_0, "Num 0" },
        { 0x0039, WPE_KEY_9, "Num 9" },
        { 0xF042, WPE_KEY_Red, "RED" },
        { 0xF045, WPE_KEY_Blue, "BLUE" },
        { 0xF051, WPE_KEY_AudioPlay, "Play" },
        { 0xF00A, WPE_KEY_AudioPause, "Pause" },
        { 0xF052, WPE_KEY_AudioStop, "Stop" },
        { 0xF05A, WPE_KEY_AudioForward, "FF" },
        { 0xF059, WPE_KEY_AudioRewind, "BW" },
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        struct titan_key key;
        CHECK(titan_keymap_lookup(cases[i].symbol, &key), "%#x unknown", cases[i].symbol);
        CHECK(key.keysym == cases[i].keysym, "%#x -> keysym %#x, want %#x", cases[i].symbol, key.keysym,
              cases[i].keysym);
        CHECK(key.name && !strcmp(key.name, cases[i].name), "%#x name %s", cases[i].symbol,
              key.name ? key.name : "(null)");
    }
    /* Arrows, OK, Back and digits carry XKB codes (evdev + 8) so WebKit fills event.code. */
    struct titan_key key;
    titan_keymap_lookup(0xF000, &key);
    CHECK(key.hardware_key_code == 105 + 8, "LEFT hardware code %u", key.hardware_key_code);
    titan_keymap_lookup(0x0031, &key);
    CHECK(key.hardware_key_code == 2 + 8, "Num 1 hardware code %u", key.hardware_key_code);
    /* Buttons with no WPE equivalent are known but carry keysym 0. */
    CHECK(titan_keymap_lookup(0xF5C9, &key) && key.keysym == 0 && !strcmp(key.name, "NETFLIX"),
          "NETFLIX %#x %s", key.keysym, key.name);
    CHECK(!titan_keymap_lookup(0xF999, &key), "unknown symbol accepted");
}

/* ---- namkeys against the fake libnam ----------------------------------- */

typedef void (*fake_deliver_fn)(uint32_t, const void *, uint32_t, int);
typedef uint32_t (*fake_u32_fn)(void);
typedef const char *(*fake_str_fn)(void);

static bool read_event(struct namkeys_event *out, int timeout_ms)
{
    struct pollfd pfd = { .fd = namkeys_fd(), .events = POLLIN };
    if (poll(&pfd, 1, timeout_ms) <= 0)
        return false;
    return namkeys_read(out);
}

static void test_namkeys_delivers_from_the_libnam_thread(const char *fake_path)
{
    void *fake = dlopen(fake_path, RTLD_NOW | RTLD_GLOBAL);
    CHECK(fake, "dlopen %s: %s", fake_path, dlerror());
    if (!fake)
        return;
    fake_deliver_fn deliver = (fake_deliver_fn)dlsym(fake, "fake_nam_deliver");
    fake_str_fn registered_name = (fake_str_fn)dlsym(fake, "fake_nam_registered_name");
    fake_u32_fn last_state = (fake_u32_fn)dlsym(fake, "fake_nam_last_state");
    fake_u32_fn unregistered = (fake_u32_fn)dlsym(fake, "fake_nam_unregistered");

    CHECK(namkeys_start("demo1", fake_path, NULL) == 0, "namkeys_start failed");
    CHECK(namkeys_fd() >= 0, "no event fd");
    CHECK(registered_name() && !strcmp(registered_name(), "demo1"), "registered as %s",
          registered_name() ? registered_name() : "(null)");

    uint8_t state[8] = { 0 };
    uint32_t fg = NAMKEYS_STATE_FOREGROUND;
    memcpy(state, &fg, 4);
    deliver(NAMKEYS_CMD_SET_STATE, state, sizeof state, 1 /* on its own thread */);
    uint8_t ev[84];
    make_window_event(ev, DWET_KEYDOWN, 0xF00B, 0, 28, 0, 1, 0);
    deliver(NAMKEYS_CMD_SEND_KEY, ev, sizeof ev, 1);
    make_window_event(ev, DWET_KEYUP, 0xF00B, 0, 28, 0, 1, 90000);
    deliver(NAMKEYS_CMD_SEND_KEY, ev, sizeof ev, 1);

    struct namkeys_event out;
    CHECK(read_event(&out, 2000) && out.type == NAMKEYS_STATE && out.state == NAMKEYS_STATE_FOREGROUND,
          "first event should be the state change");
    CHECK(read_event(&out, 2000) && out.type == NAMKEYS_KEY && out.pressed && out.key_symbol == 0xF00B,
          "second event should be OK down");
    CHECK(read_event(&out, 2000) && out.type == NAMKEYS_KEY && !out.pressed, "third event should be OK up");
    CHECK(!read_event(&out, 50), "spurious event");

    CHECK(namkeys_request_state(NAMKEYS_STATE_BACKGROUND) == 0, "request_state failed");
    CHECK(last_state() == NAMKEYS_STATE_BACKGROUND, "manager saw state %u", last_state());

    namkeys_stop();
    CHECK(unregistered() == 1, "LIBNAM_APP_Unregister not called once (%u)", unregistered());
    CHECK(namkeys_fd() < 0, "fd still open after stop");
}

/* The freeze of 2026-12-22: told to end, we still asked for BACKGROUND and unregistered at once. */
static void test_leave_does_not_race_appmgr(const char *fake_path)
{
    void *fake = dlopen(fake_path, RTLD_NOW);
    void (*deliver)(uint32_t, const void *, uint32_t, int) = (void (*)(uint32_t, const void *, uint32_t, int))dlsym(fake, "fake_nam_deliver");
    void (*answer_after)(int) = (void (*)(int))dlsym(fake, "fake_nam_answer_after");
    uint32_t (*requests)(void) = (uint32_t (*)(void))dlsym(fake, "fake_nam_state_requests");
    uint32_t (*early)(void) = (uint32_t (*)(void))dlsym(fake, "fake_nam_unregistered_too_early");
    uint32_t (*unregistered)(void) = (uint32_t (*)(void))dlsym(fake, "fake_nam_unregistered");
    uint32_t before, gone;
    uint8_t state[8] = { 0 };
    const uint32_t told[] = { NAMKEYS_STATE_KILL, NAMKEYS_STATE_BACKGROUND };

    answer_after(100);
    for (int i = 0; i < 2; i++) { /* appmgr told us to go: nothing more to ask */
        CHECK(namkeys_start("demo1", fake_path, NULL) == 0, "start");
        before = requests(); gone = unregistered();
        memcpy(state, &told[i], 4);
        deliver(NAMKEYS_CMD_SET_STATE, state, sizeof state, 1);
        namkeys_leave();
        CHECK(requests() == before, "asked for a state after being told %u", told[i]);
        CHECK(unregistered() == gone + 1 && namkeys_fd() < 0, "did not sign off");
        usleep(200000);
    }
    /* our own exit, also after having been told BACKGROUND and then FOREGROUND */
    CHECK(namkeys_start("demo1", fake_path, NULL) == 0, "start");
    before = requests(); gone = unregistered();
    deliver(NAMKEYS_CMD_SET_STATE, state, sizeof state, 1);
    uint32_t fg = NAMKEYS_STATE_FOREGROUND;
    memcpy(state, &fg, 4);
    deliver(NAMKEYS_CMD_SET_STATE, state, sizeof state, 1);
    namkeys_leave();
    CHECK(requests() == before + 1, "BACKGROUND not asked for on our own exit");
    CHECK(unregistered() == gone + 1, "did not sign off");
    CHECK(early() == 0, "unregistered while appmgr was sending (%u)", early());
    usleep(200000);
    /* appmgr never answers: still end, within a bounded time */
    answer_after(-1);
    CHECK(namkeys_start("demo1", fake_path, NULL) == 0, "start");
    struct timespec a, b;
    clock_gettime(CLOCK_MONOTONIC, &a);
    namkeys_leave();
    clock_gettime(CLOCK_MONOTONIC, &b);
    CHECK((b.tv_sec - a.tv_sec) * 1000 + (b.tv_nsec - a.tv_nsec) / 1000000 < 2000, "leave took too long");
    namkeys_leave(); /* a second call does nothing */
}

int main(int argc, char **argv)
{
    if (argc != 2 || argv[1][0] != '/') {
        fprintf(stderr, "usage: %s /absolute/path/to/fake-libnam.so\n", argv[0]);
        return 2;
    }
    test_decode_key_down_and_up();
    test_decode_ignores_non_key_window_events();
    test_decode_state_changes();
    test_decode_keeps_unknown_commands_raw();
    test_keymap_matches_the_remote();
    test_namkeys_delivers_from_the_libnam_thread(argv[1]);
    test_leave_does_not_race_appmgr(argv[1]);
    if (g_failures) {
        fprintf(stderr, "%d check(s) failed\n", g_failures);
        return 1;
    }
    printf("all input tests passed\n");
    return 0;
}

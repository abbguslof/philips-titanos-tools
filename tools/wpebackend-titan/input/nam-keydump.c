/* nam-keydump: register with the TV's app manager (libnam) and print what
 * appmgr sends it, decoding remote keys.
 *
 *   nam-keydump [--fg] [--seconds N] NAM_NAME
 *
 * appmgr matches a registration to an nvt.app.ini app by pid (the process it
 * launched, or that process's child), not by NAM_NAME. Run this from an ini
 * entry's program= wrapper (exec it), or appmgr ignores its requests and sends
 * it no keys. The stock apps use names such as COM.NOVATEK.NFLX.
 *
 * --fg          ask appmgr for the foreground after registering
 *               (LIBNAM_APP_ChangeState(EN_LIBNAM_STATE_FORE_GROUND)).
 * --seconds N   give the foreground back and exit after N seconds (default 60).
 *               While in the foreground this tool receives the remote, so the
 *               limit keeps the TV usable if nothing else gives it back.
 * The EXIT button also gives the foreground back; appmgr's KILL ends the tool.
 *
 * Environment: NAMKEYS_LIBNAM, NAMKEYS_LIBNPC (defaults under /mtd_apexe/board/lib/nlib).
 */
#define _GNU_SOURCE
#include "namkeys.h"
#include "titan-keymap.h"
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static volatile sig_atomic_t g_quit;

static void on_signal(int sig)
{
    (void)sig;
    g_quit = 1;
}

static const char *state_name(uint32_t state)
{
    switch (state) {
    case NAMKEYS_STATE_PAUSE: return "PAUSE";
    case NAMKEYS_STATE_BACKGROUND: return "BACKGROUND";
    case NAMKEYS_STATE_FOREGROUND: return "FOREGROUND";
    case NAMKEYS_STATE_KILL: return "KILL";
    default: return "?";
    }
}

static double now_s(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

int main(int argc, char **argv)
{
    int want_fg = 0, seconds = 60;
    const char *name = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--fg"))
            want_fg = 1;
        else if (!strcmp(argv[i], "--seconds") && i + 1 < argc)
            seconds = atoi(argv[++i]);
        else
            name = argv[i];
    }
    if (!name || seconds <= 0) {
        fprintf(stderr, "usage: %s [--fg] [--seconds N] APP_NAME\n", argv[0]);
        return 2;
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    const char *libnam = getenv("NAMKEYS_LIBNAM");
    const char *libnpc = getenv("NAMKEYS_LIBNPC");
    if (!libnam)
        libnam = "/mtd_apexe/board/lib/nlib/libnam.so";
    if (!libnpc)
        libnpc = "/mtd_apexe/board/lib/nlib/libnpc.so";
    if (namkeys_start(name, libnam, libnpc) != 0)
        return 1;
    printf("registered as %s (pid %d), %d s\n", name, (int)getpid(), seconds);
    if (want_fg)
        printf("request FOREGROUND -> %d\n", namkeys_request_state(NAMKEYS_STATE_FOREGROUND));

    double deadline = now_s() + seconds;
    while (!g_quit) {
        int left_ms = (int)((deadline - now_s()) * 1000);
        if (left_ms <= 0) {
            printf("time is up\n");
            break;
        }
        struct pollfd pfd = { .fd = namkeys_fd(), .events = POLLIN };
        if (poll(&pfd, 1, left_ms > 500 ? 500 : left_ms) <= 0)
            continue;
        struct namkeys_event ev;
        while (namkeys_read(&ev)) {
            switch (ev.type) {
            case NAMKEYS_KEY: {
                struct titan_key key = { 0, 0, "?" };
                titan_keymap_lookup(ev.key_symbol, &key);
                printf("KEY %-4s sym=%#06x (%s) id=%#x code=%d mods=%#x t=%u -> wpe %#x hw %u\n",
                       ev.pressed ? "down" : "up", ev.key_symbol, key.name, ev.key_id, ev.key_code,
                       ev.modifiers, ev.time_ms, key.keysym, key.hardware_key_code);
                if (ev.pressed && ev.key_symbol == 0xF062 /* EXIT */)
                    printf("EXIT: request BACKGROUND -> %d\n", namkeys_request_state(NAMKEYS_STATE_BACKGROUND));
                break;
            }
            case NAMKEYS_STATE:
                printf("STATE %u (%s)\n", ev.state, state_name(ev.state));
                if (ev.state == NAMKEYS_STATE_KILL)
                    g_quit = 1;
                break;
            case NAMKEYS_SUSPEND:
                printf("SUSPEND\n");
                break;
            case NAMKEYS_RESUME:
                printf("RESUME\n");
                break;
            default:
                printf("CMD %#x raw", ev.command);
                for (size_t i = 0; i < sizeof ev.raw; i++)
                    printf(" %02x", ev.raw[i]);
                printf("\n");
                break;
            }
        }
    }
    printf("request BACKGROUND -> %d\n", namkeys_request_state(NAMKEYS_STATE_BACKGROUND));
    namkeys_stop();
    return 0;
}

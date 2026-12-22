/* namkeys: receive the TV remote through the vendor app manager (appmgr), the
 * way the TV's IPCKEY apps (nbrowser, Netflix, YouTube) do.
 *
 * The process registers with appmgr through libnam (board/lib/nlib/libnam.so)
 * under its nvt.app.ini name. While appmgr has it in the foreground, every
 * remote key arrives as EN_LIBNAM_MCMD_SEND_KEY carrying a DirectFB 1.7
 * DFBWindowEvent; state changes arrive as EN_LIBNAM_MCMD_SET_STATE. libnam
 * calls back on its own thread; namkeys queues the events on a pipe for the
 * caller's main loop.
 *
 * The app's ini entry needs property IPCKEY (appmgr readme: "send DFB event by NAM").
 */
#ifndef NAMKEYS_H
#define NAMKEYS_H

#include <stdbool.h>
#include <stdint.h>

/* EN_LIBNAM_MCMD_* (values from nvtdet's DWARF) */
#define NAMKEYS_CMD_SET_STATE              0x10000000u
#define NAMKEYS_CMD_SHORTCUT               0x10000003u
#define NAMKEYS_CMD_CONTROL_APP_SUSPEND    0x10434653u
#define NAMKEYS_CMD_CONTROL_APP_RESUME     0x10434657u
#define NAMKEYS_CMD_SEND_KEY               0x10455600u
#define NAMKEYS_CMD_SEND_KEY_NON_DFB       0x10455601u
#define NAMKEYS_CMD_SEND_JSONCOMMAND       0x4a534f4eu

/* EN_LIBNAM_STATE_* */
#define NAMKEYS_STATE_PAUSE      1u
#define NAMKEYS_STATE_BACKGROUND 2u
#define NAMKEYS_STATE_FOREGROUND 3u
#define NAMKEYS_STATE_KILL       4u

enum namkeys_event_type {
    NAMKEYS_KEY = 1,
    NAMKEYS_STATE,
    NAMKEYS_SUSPEND,
    NAMKEYS_RESUME,
    NAMKEYS_OTHER,
};

struct namkeys_event {
    enum namkeys_event_type type;
    uint32_t command;     /* the EN_LIBNAM_MCMD_* code */
    /* NAMKEYS_KEY */
    bool pressed;
    uint32_t key_symbol;  /* DFBInputDeviceKeySymbol */
    uint32_t key_id;      /* DFBInputDeviceKeyIdentifier */
    int32_t key_code;     /* raw code, -1 if none */
    uint32_t modifiers;   /* DFBInputDeviceModifierMask */
    uint32_t time_ms;
    /* NAMKEYS_STATE */
    uint32_t state;
    /* NAMKEYS_OTHER: the first payload bytes, for logging */
    uint8_t raw[32];
};

/* Decodes one appmgr command. Returns false when it carries nothing to report. */
bool namkeys_decode(uint32_t command, const void *payload, struct namkeys_event *out);

/* Loads libnam (libnpc_path is loaded first when given, since libnam needs it
 * and the board's nlib directory is usually not on LD_LIBRARY_PATH) and
 * registers app_name. Returns 0 on success. */
int namkeys_start(const char *app_name, const char *libnam_path, const char *libnpc_path);

/* Readable when events are queued; -1 when not started. */
int namkeys_fd(void);

/* Takes one queued event; false when none is left. Call from one thread. */
bool namkeys_read(struct namkeys_event *out);

/* Asks appmgr for a new state (LIBNAM_APP_ChangeState): FOREGROUND, BACKGROUND or KILL. */
int namkeys_request_state(uint32_t state);

/* Signs off for good. appmgr waits forever, and with it every app switch on the
 * TV, if it is about to send us something when we unregister. So: when appmgr
 * has already told us to go to the background or to end, ask for nothing more;
 * otherwise ask for BACKGROUND and wait (at most 1 s) until appmgr has passed it
 * on. Then give the last reply time to leave, and unregister. */
void namkeys_leave(void);

/* Unregisters at once. Only safe when appmgr has nothing to send. */
void namkeys_stop(void);

#endif /* NAMKEYS_H */

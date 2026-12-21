/* namapps: ask the TV's app manager about other apps, and to bring one to the foreground.
 * Uses the same firmware library as the remote-control input (libnam.so), through the
 * interface documented in docs/research/60 of philips-titanos-tools. */
#ifndef NAMAPPS_H
#define NAMAPPS_H
#include <stdint.h>

/* App states as LIBNAM_APP_ProbeProcess reports them. */
#define NAMAPPS_STATE_STOPPED 0u
#define NAMAPPS_STATE_UNKNOWN 65535u   /* no such app, or switched off in nvt.app.ini */

/* Loads libnam (shared with namkeys when that is running). Returns 0 on success. */
int namapps_init(const char *libnam_path, const char *libnpc_path);
/* pid and state of the app named as in nvt.app.ini. Returns 0 on success. */
int namapps_probe(const char *app, uint32_t *pid, uint32_t *state);
/* Asks the app manager to switch the app on (bring it to the foreground). Returns 0 on success. */
int namapps_switch_on(const char *app, const char *argument);
#endif

/* TV settings channel between the home page and the script in the TV's own UI page (titan-settings.js).
 * That script asks for work over HTTP on 127.0.0.1; see settings.c. */
#ifndef TITAN_SETTINGS_H
#define TITAN_SETTINGS_H
/* Called on the listener's thread. All three strings are checked and hold no quotes, backslashes or control characters. */
typedef void (*settings_answer_fn)(unsigned id, const char *status, const char *values);
/* token_file: a script line holding the shared token as 64 hex digits. 0, or -1 if there is no channel. */
int settings_start(const char *token_file, int port, settings_answer_fn answer);
/* name "get" reads everything; otherwise sets one value. Returns the command's id, 0 if refused, or
 * -1 while another command is waiting. */
int settings_send(const char *name, int value);
#endif

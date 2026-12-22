/* PC test server: settings-test <token file> <port>. Reads "name value" lines from stdin, prints ids and answers. */
#include "settings.h"
#include <stdio.h>
static void answer(unsigned id, const char *s, const char *v) { printf("answer %u %s [%s]\n", id, s, v); fflush(stdout); }
int main(int c, char **v) {
    char name[64]; int value, port;
    if (c < 3 || sscanf(v[2], "%d", &port) != 1 || settings_start(v[1], port, answer)) { puts("no channel"); return 1; }
    puts("listening"); fflush(stdout);
    while (scanf("%63s %d", name, &value) == 2) { printf("sent %s %d -> %d\n", name, value, settings_send(name, value)); fflush(stdout); }
    return 0;
}

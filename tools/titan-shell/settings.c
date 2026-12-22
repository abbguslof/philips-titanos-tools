/* The listener behind settings.h. One thread, one request at a time, 127.0.0.1 only.
 *
 * The TV's page sends POST /next with the answer to its previous command as the body, and the request
 * is held until there is a new command (or 20 s pass). Every request needs the token in a header, which
 * a web page cannot know; a wrong one gets an empty 403. Commands carry an absolute value and an expiry
 * time, so that one picked up late is not applied. */
#define _GNU_SOURCE
#include "settings.h"
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define HOLD_MS 20000
#define EXPIRY_MS 3000   /* a command not picked up by then is dropped */
#define GIVE_UP_MS 6000  /* no answer by then: let the next command through */
#define READ_MS 100      /* a client has this long to send its whole request */

/* The same names and limits as in titan-settings.js, which checks each value again. */
static const struct { const char *name; int min, max; } k_settings[] = {
    { "get", 0, 0 },
    { "contrast", 0, 100 }, { "brightness", 0, 100 }, { "video_contrast", 0, 100 }, { "gamma", 0, 8 },
    { "light_sensor", 0, 1 }, { "colour", 0, 100 }, { "colour_enhancement", 0, 3 }, { "colour_temperature", 0, 3 },
    { "sharpness", 0, 10 }, { "texture", 0, 1 }, { "noise_reduction", 0, 3 }, { "artefact_reduction", 0, 3 },
    { "motion_style", 0, 5 }, { "dolby_vision_note", 0, 1 }, { "picture_format", 7, 10 },
    { "motion_clarity", 0, 1 }, { "sound_style", 0, 6 }, { "clear_dialogue", 0, 1 }, { "dolby_atmos", 0, 2 },
    { "ai_equalizer", 0, 1 }, { "auto_volume", 0, 2 }, { "delta_volume", 0, 24 }, { "tv_placement", 0, 1 },
    { "earc", 0, 1 }, { "digital_format", 1, 4 }, { "digital_levelling", 0, 2 }, { "digital_delay", 0, 1 },
    { "digital_offset", 0, 60 }, { "subwoofer_out", 0, 1 }, { "sleep_timer", 0, 180 }, { "switch_off_timer", 0, 8 },
    { "no_signal_timer", 0, 2 }, { "power_on", 0, 1 }, { "screensaver", 0, 6 }, { "easylink", 0, 1 },
    { "easylink_remote", 0, 1 }, { "auto_movie", 0, 1 }, { "daylight_saving", 0, 2 }, { "wake_lan", 0, 1 },
    { "wake_home", 0, 1 }, { "media_renderer", 0, 1 }, { "universal_access", 0, 1 }, { "hearing_impaired", 0, 1 },
    { "audio_description", 0, 1 }, { "mixed_volume", 0, 64 }, { "audio_effects", 0, 1 }, { "speech_type", 0, 1 },
    { "dialogue_enhancement", 0, 9 }, { "voice_guidance", 0, 1 }, { "speech_rate", 0, 2 },
    { "speech_volume", 0, 2 }, { "text_magnification", 0, 1 }, { "picture_style", 0, 64 }, { "hdmi_a", 0, 2 },
    { "hdmi_b", 0, 2 }, { "hdmi_c", 0, 2 }, { "ambilight", 0, 6 }, { "ambilight_brightness", 0, 10 },
};

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static struct { unsigned id; int state; char name[32]; int value; long long at, wall; } g_cmd; /* state: 0 none, 1 waiting, 2 handed out */
static unsigned g_last_id;
static char g_token[65], g_host[32];
static int g_listen = -1;
static settings_answer_fn g_answer;

static long long now_ms(clockid_t clock) {
    struct timespec t;
    clock_gettime(clock, &t);
    return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

int settings_send(const char *name, int value) {
    size_t i, n = sizeof k_settings / sizeof *k_settings;
    for (i = 0; i < n && strcmp(k_settings[i].name, name); i++) {}
    if (g_listen < 0 || i == n || value < k_settings[i].min || value > k_settings[i].max) return 0;
    pthread_mutex_lock(&g_lock);
    long long t = now_ms(CLOCK_MONOTONIC);
    int id = -1;
    if (!g_cmd.state || t - g_cmd.at > GIVE_UP_MS) {
        if (++g_last_id > 0x3fffffff) g_last_id = 1;
        id = (int)(g_cmd.id = g_last_id);
        g_cmd.state = 1; g_cmd.value = value; g_cmd.at = t; g_cmd.wall = now_ms(CLOCK_REALTIME);
        snprintf(g_cmd.name, sizeof g_cmd.name, "%s", name);
    }
    pthread_mutex_unlock(&g_lock);
    return id;
}

/* Copies the next command into out. 1 if there was one. */
static int take(char *out, size_t size) {
    int got = 0;
    pthread_mutex_lock(&g_lock);
    if (g_cmd.state == 1) {
        if (now_ms(CLOCK_MONOTONIC) - g_cmd.at > EXPIRY_MS) g_cmd.state = 0;
        else {
            snprintf(out, size, "%u %lld %s %d", g_cmd.id, g_cmd.wall + EXPIRY_MS, g_cmd.name, g_cmd.value);
            g_cmd.state = 2;
            got = 1;
        }
    }
    pthread_mutex_unlock(&g_lock);
    return got;
}

/* "<id> <status> <values>": passed on only if it answers the command that is out and is plain text. */
static void take_answer(char *body) {
    unsigned id;
    char status[16];
    int at = 0;
    if (sscanf(body, "%u %15[a-z] %n", &id, status, &at) < 2 || !at) return;
    const char *values = body + at;
    for (const char *p = values; *p; p++)
        if (!isalnum((unsigned char)*p) && !strchr("_=;:|,. +-", *p)) return;
    pthread_mutex_lock(&g_lock);
    int ours = g_cmd.state == 2 && g_cmd.id == id;
    if (ours) g_cmd.state = 0;
    pthread_mutex_unlock(&g_lock);
    if (ours) g_answer(id, status, values);
}

static void reply(int fd, const char *status, const char *origin, const char *body) {
    char out[1024];
    int n = snprintf(out, sizeof out, "HTTP/1.1 %s\r\nContent-Type: text/plain\r\nContent-Length: %zu\r\nCache-Control: no-store\r\nConnection: close\r\n", status, strlen(body));
    if (origin)
        n += snprintf(out + n, sizeof out - n, "Access-Control-Allow-Origin: %s\r\nAccess-Control-Allow-Methods: POST\r\n"
                      "Access-Control-Allow-Headers: x-titan-token\r\nAccess-Control-Allow-Private-Network: true\r\nAccess-Control-Max-Age: 600\r\n", origin);
    n += snprintf(out + n, sizeof out - n, "\r\n%s", body);
    (void)!send(fd, out, (size_t)n, MSG_NOSIGNAL);
}

/* The value of a header, ended with a 0 in place; NULL if missing. Call once per header. */
static char *header(char *head, const char *name) {
    size_t n = strlen(name);
    for (char *p = strstr(head, "\r\n"); p; p = strstr(p, "\r\n")) {
        p += 2;
        if (!strncasecmp(p, name, n) && p[n] == ':') {
            p += n + 1;
            while (*p == ' ') p++;
            return p;
        }
    }
    return NULL;
}
static int is(const char *value, const char *want) {
    size_t n = strlen(want);
    return value && !strncmp(value, want, n) && value[n] == '\r';
}

static void serve(int fd) {
    char buf[8192];
    size_t used = 0, want = 0;
    char *body = NULL;
    long long end = now_ms(CLOCK_MONOTONIC) + READ_MS;
    while (!body || used < want) {
        struct pollfd p = { .fd = fd, .events = POLLIN };
        long long left = end - now_ms(CLOCK_MONOTONIC);
        if (left <= 0 || used >= sizeof buf - 1 || poll(&p, 1, (int)left) <= 0) return;
        ssize_t n = recv(fd, buf + used, sizeof buf - 1 - used, 0);
        if (n <= 0) return;
        used += (size_t)n;
        buf[used] = 0;
        if (memchr(buf + used - n, 0, (size_t)n)) return;
        if (!body && (body = strstr(buf, "\r\n\r\n"))) {
            body[2] = 0; /* ends the headers, keeps the last line's \r\n */
            body += 4;
            const char *len = header(buf, "Content-Length");
            long length = len ? strtol(len, NULL, 10) : 0;
            if (length < 0 || length > 4096) return;
            want = (size_t)(body - buf) + (size_t)length;
            if (want >= sizeof buf) return;
        }
        if (body && used < want) continue;
    }
    buf[want] = 0;
    const char *from = header(buf, "Origin"), *origin = is(from, "null") ? "null" : is(from, "file://") ? "file://" : NULL;
    if (!origin || !is(header(buf, "Host"), g_host)) { reply(fd, "403 Forbidden", NULL, ""); return; }
    if (!strncmp(buf, "OPTIONS /next ", 14)) { reply(fd, "204 No Content", origin, ""); return; }
    if (strncmp(buf, "POST /next ", 11) || !is(header(buf, "X-Titan-Token"), g_token)) { reply(fd, "403 Forbidden", NULL, ""); return; }
    static int seen;
    if (!seen++) { printf("  [settings] the TV's page is connected\n"); fflush(stdout); }
    take_answer(body);
    char command[128] = "";
    for (long long until = now_ms(CLOCK_MONOTONIC) + HOLD_MS; now_ms(CLOCK_MONOTONIC) < until && !take(command, sizeof command);) {
        struct pollfd p = { .fd = fd, .events = POLLIN | POLLRDHUP };
        if (poll(&p, 1, 40) > 0) return; /* the page went away */
    }
    reply(fd, "200 OK", origin, command);
}

static void *listener(void *address) {
    /* The port may still be held by a titan-render that is closing. */
    while (bind(g_listen, (struct sockaddr *)address, sizeof(struct sockaddr_in)) || listen(g_listen, 8)) usleep(500000);
    for (;;) {
        int fd = accept4(g_listen, NULL, NULL, SOCK_CLOEXEC);
        if (fd < 0) {
            if (errno != EINTR && errno != ECONNABORTED) usleep(200000);
            continue;
        }
        serve(fd);
        shutdown(fd, SHUT_WR);
        close(fd);
    }
    return NULL;
}

int settings_start(const char *token_file, int port, settings_answer_fn answer) {
    char line[256] = "";
    FILE *f = token_file ? fopen(token_file, "re") : NULL;
    if (!f) return -1;
    if (!fgets(line, sizeof line, f)) line[0] = 0;
    fclose(f);
    const char *quote = strchr(line, '"');
    if (!quote || strspn(quote + 1, "0123456789abcdef") != 64 || quote[65] != '"') return -1;
    memcpy(g_token, quote + 1, 64);
    snprintf(g_host, sizeof g_host, "127.0.0.1:%d", port);
    g_answer = answer;
    int fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0), one = 1;
    static struct sockaddr_in a;
    a = (struct sockaddr_in){ .sin_family = AF_INET, .sin_port = htons((unsigned short)port), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    pthread_t thread;
    if (fd < 0) return -1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    g_listen = fd;
    if (pthread_create(&thread, NULL, listener, &a)) { close(fd); g_listen = -1; return -1; }
    pthread_detach(thread);
    return 0;
}

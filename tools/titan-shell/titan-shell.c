/* titan-shell — M2.3/M3.1 skeleton.
 *
 * Replaces TPV browser.out for B.3 Option: our own modern-Chromium host.
 * This SKELETON validates the B.3 architecture without the WebKit engine:
 *  - opens all 8 Vewd IPC surfaces (/brctl_mq read, /brpxy_mq write, /brpxy_evt_mq read)
 *  - attaches POSIX shm /dev/shm/brctl_shm (192 KB) read+write
 *  - reads /mnt/browser files for device-info
 *  - stubs 10 priority feapi_* functions
 *  - runs an event loop: reads /brctl_mq + /brpxy_evt_mq, logs everything
 *  - sends test NTF to /brpxy_mq to prove outbound works
 *
 * Built with Bootlin armv7-eabihf GCC 12.3 (matches TV libstdc++ 3.4.30).
 * Pure C (no C++) to match M1 harness style — no libstdc++ dependency.
 */

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
#include <mqueue.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/select.h>
#include <sys/time.h>
#include <signal.h>
#include <time.h>
#include <errno.h>

/* --- Vewd BRCTL / BRPXY protocol (from research/nbrowser-capability-inventory-2026-12-18.md §19) --- */

#define BRCTL_MQ_NAME        "/brctl_mq"       /* jsplugins + BRPXY loopback → us (we read) */
#define BRPXY_MQ_NAME        "/brpxy_mq"       /* us → BRPXY (80-byte packets) */
#define BRPXY_EVT_MQ_NAME    "/brpxy_evt_mq"   /* BRPXY → us (events) */

#define BRCTL_SHM_NAME       "brctl_shm"       /* POSIX shm under /dev/shm/ */
#define BRCTL_SHM_SIZE       0x2ee24           /* live object size: 191,972 bytes */

/* brctl_mq_msg (EXT, 7668 = 0x1df4 bytes) — jsplugins / BRPXY -> us.
 * Offsets confirmed by decompile:
 *   +0x0000 cmd, +0x0004 url[0xc00], +0x0027 yt_video_id (inside/overlaid on url
 *   area, access via BRCTL_MSG_YT_ID), +0x0c14 sub_label[0x101],
 *   +0x0d16 param1[0x1f], +0x0d35 param2[0x1f], +0x0d54 param3[0x1f]. */
struct brctl_mq_msg {
    uint32_t cmd;             /* +0x0000, BRCTL_CMD_* enum */
    char     url[0xc00];      /* +0x0004, strncpy'd URL for navigation/app launch */
    char     _pad_sub[0x10];  /* +0x0c04..+0x0c13 pad to sub_label */
    char     sub_label[0x101];/* +0x0c14, e.g. "YoutubeSearch" or app name (257 B) */
    char     _pad_p[0x1];     /* +0x0d15 pad to param1 */
    char     param1[0x1f];    /* +0x0d16 (31 bytes) */
    char     param2[0x1f];    /* +0x0d35 (31 bytes) */
    char     param3[0x1f];    /* +0x0d54 (31 bytes) */
    char     _rest[0x1081];   /* +0x0d73..+0x1df3 fills to 7668 bytes */
};
#define BRCTL_MSG_YT_ID(m) ((const char *)((const uint8_t *)(m) + 0x27))

/* BRCTL_CMD_* integer values from BCI_strings[103] at browser.out 0xc0120 */
enum {
    BRCTL_CMD_OPEN_URL                = 0x00,
    BRCTL_CMD_RELOAD                  = 0x01,
    BRCTL_CMD_STOP                    = 0x02,
    BRCTL_CMD_SET_LANGUAGE            = 0x05,
    BRCTL_CMD_KEY                     = 0x07,
    BRCTL_CMD_GOTO_YTLB               = 0x13,
    BRCTL_CMD_POST_URL                = 0x1d,
    BRCTL_CMD_GOTO_NETFLIX            = 0x21,
    BRCTL_CMD_A2A_C2H                 = 0x32,
    BRCTL_CMD_A2A_SEND_MSG            = 0x33,
    BRCTL_CMD_GOTO_INTERNET           = 0x46,
    BRCTL_CMD_GOTO_AMAZON_IN_VIDEO    = 0x47,
    BRCTL_CMD_LAUNCH_YOUTUBE_COBALT   = 0x4f,
    BRCTL_CMD_LOAD_HTML_APP           = 0x54,
    BRCTL_CMD_SET_PARENTAL_RATING     = 0x64,
    BRCTL_CMD_SET_CONN_SOURCE_ADDED   = 0x65,
    BRCTL_CMD_SET_CONN_SOURCE_REMOVED = 0x66,
};

/* BRPXY_NTF_* codes (outbound via /brpxy_mq) — from peer's brpxy-tables-full.txt */
enum {
    BRPXY_NTF_ENTER_YTLB              = 0x12,
    BRPXY_NTF_ENTER_NETFLIX           = 0x17,
    BRPXY_NTF_ENTER_AMAZON_IN_VIDEO   = 0x35,
    BRPXY_NTF_ENTER_FVPAPP            = 0x36,
    BRPXY_NTF_APP_LOAD                = 0x38,
    BRPXY_NTF_LAUNCH_APP_FROM_3RD     = 0x3d,  /* YouTube/Cobalt handler emits this */
    BRPXY_NTF_LOAD_HTML_APP           = 0x4b,
    BRPXY_NTF_NETFLIX_DEEPLINK        = 0x52,
    BRPXY_NTF_3RD_APP_NAME            = 0x55,  /* GOTO_INTERNET handler emits this */
    BRPXY_NTF_ENTER_DISNEY            = 0x5a,
    BRPXY_NTF_CMP_OPEN                = 0x5c,
    BRPXY_NTF_OPEN_TOU                = 0x71,
    BRPXY_NTF_OPEN_CMP                = 0x72,
    BRPXY_NTF_OPEN_OFFLINELAUNCHER    = 0x73,
};

/* brctl_send_brpxy_ntf packet to /brpxy_mq — 80 bytes:
 *   uint32_t window_id, brpxy_code, p3, p4;  + 64 zero bytes */
struct brpxy_ntf_packet {
    uint32_t window_id;
    uint32_t brpxy_code;
    uint32_t p3;
    uint32_t p4;
    char     zero_tail[64];
};

/* --- global state --- */
static mqd_t g_brctl_mq      = (mqd_t)-1;
static mqd_t g_brpxy_mq      = (mqd_t)-1;
static mqd_t g_brpxy_evt_mq  = (mqd_t)-1;
static void *g_brctl_shm     = NULL;
static volatile int g_stop   = 0;

static void sig_handler(int sig) { g_stop = 1; }

/* --- helpers --- */

static mqd_t open_mq_read(const char *name) {
    mqd_t m = mq_open(name, O_RDONLY | O_NONBLOCK);
    if (m == (mqd_t)-1) {
        /* may need O_CREAT if we're first (unlikely under live TV) */
        struct mq_attr attr = { .mq_flags = 0, .mq_maxmsg = 10, .mq_msgsize = 8192, .mq_curmsgs = 0 };
        m = mq_open(name, O_RDONLY | O_NONBLOCK | O_CREAT, 0666, &attr);
    }
    printf("[mq] open-read %s = %d (errno=%d)\n", name, (int)m, errno);
    return m;
}
static mqd_t open_mq_write(const char *name) {
    mqd_t m = mq_open(name, O_WRONLY | O_NONBLOCK);
    printf("[mq] open-write %s = %d (errno=%d)\n", name, (int)m, errno);
    return m;
}

static void send_ntf(uint32_t window_id, uint32_t code, uint32_t p3, uint32_t p4) {
    if (g_brpxy_mq == (mqd_t)-1) { printf("[ntf] skipped: no brpxy_mq\n"); return; }
    struct brpxy_ntf_packet pkt = { window_id, code, p3, p4, { 0 } };
    ssize_t n = mq_send(g_brpxy_mq, (const char*)&pkt, sizeof pkt, 0);
    printf("[ntf] send code=0x%02x (wid=%u p3=%u p4=%u) -> %zd (errno=%d)\n",
           code, window_id, p3, p4, n, errno);
}

/* --- device-info getters (file-backed, per nbrowser-capability-inventory §19) --- */

static int read_file_to_buf(const char *path, char *buf, size_t cap) {
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    size_t n = fread(buf, 1, cap - 1, f);
    fclose(f);
    while (n > 0 && (buf[n-1] == '\n' || buf[n-1] == '\r')) n--;
    buf[n] = 0;
    return (int)n;
}

static void feapi_getDeviceId(char *out, size_t cap)  { read_file_to_buf("/mnt/browser/device_id.txt",  out, cap); }
static void feapi_getAdId(char *out, size_t cap)      { read_file_to_buf("/mnt/browser/iFA_id.txt",     out, cap); }
static void feapi_getSWVersion(char *out, size_t cap) { read_file_to_buf("/mnt/browser/nettv/nettv_ver.txt", out, cap); }

/* --- 10 priority feapi_* stubs. In production: wired into WPE JSC bindings. --- */

static void feapi_goto_Netflix(void)   { printf("  feapi_goto_Netflix()\n");   send_ntf(1, BRPXY_NTF_ENTER_NETFLIX, 0, 0); }
static void feapi_goto_Youtube(void)   { printf("  feapi_goto_Youtube()\n");   send_ntf(1, BRPXY_NTF_LAUNCH_APP_FROM_3RD, 0, 0); }
static void feapi_goto_Disney(void)    { printf("  feapi_goto_Disney()\n");    send_ntf(1, BRPXY_NTF_LOAD_HTML_APP, 0, 0); /* uses LOAD_HTML_APP with disney URL */ }
static void feapi_goto_AIV(void)       { printf("  feapi_goto_AIV()\n");       send_ntf(1, BRPXY_NTF_ENTER_AMAZON_IN_VIDEO, 0, 0); }
static void feapi_goto_Internet(void)  { printf("  feapi_goto_Internet()\n");  send_ntf(1, BRPXY_NTF_3RD_APP_NAME, 0, 0); }
static void feapi_goto_FVPAPP(void)    { printf("  feapi_goto_FVPAPP()\n");    send_ntf(1, BRPXY_NTF_ENTER_FVPAPP, 0, 0); }
static void feapi_load_App(const char *url) { printf("  feapi_load_App(%s)\n", url); send_ntf(1, BRPXY_NTF_LOAD_HTML_APP, 0, 0); }

/* --- main --- */

int main(int argc, char **argv) {
    printf("=== titan-shell M2.3/M3.1 skeleton ===\n");
    printf("built: %s %s (TPN256E, armv7-eabihf, GCC 12.3)\n\n", __DATE__, __TIME__);
    signal(SIGINT, sig_handler);
    signal(SIGTERM, sig_handler);

    /* 1. Device-info from files */
    char buf[256];
    printf("[devinfo]\n");
    feapi_getDeviceId(buf,  sizeof buf); printf("  deviceId   = %s\n", buf);
    feapi_getAdId(buf,      sizeof buf); printf("  adId       = %s\n", buf);
    feapi_getSWVersion(buf, sizeof buf); printf("  swVersion  = %s\n", buf);
    printf("\n");

    /* 2. Open all 3 mqs */
    printf("[ipc]\n");
    g_brctl_mq     = open_mq_read(BRCTL_MQ_NAME);
    g_brpxy_mq     = open_mq_write(BRPXY_MQ_NAME);
    g_brpxy_evt_mq = open_mq_read(BRPXY_EVT_MQ_NAME);
    printf("\n");

    /* 3. Attach brctl_shm */
    int fd = shm_open(BRCTL_SHM_NAME, O_RDWR, 0666);
    if (fd >= 0) {
        g_brctl_shm = mmap(NULL, BRCTL_SHM_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        if (g_brctl_shm == MAP_FAILED) g_brctl_shm = NULL;
        close(fd);
    }
    printf("[shm] /dev/shm/%s @ %p (%zu B)\n\n", BRCTL_SHM_NAME, g_brctl_shm, (size_t)BRCTL_SHM_SIZE);

    /* 4. Fire test NTF: ENTER_NETFLIX */
    printf("[feapi] firing feapi_goto_Netflix() as proof-of-wire\n");
    feapi_goto_Netflix();
    printf("\n");

    /* 5. Event loop: 10s polling /brctl_mq + /brpxy_evt_mq */
    printf("[loop] polling /brctl_mq + /brpxy_evt_mq for 10 seconds...\n");
    struct timespec start, now;
    clock_gettime(CLOCK_MONOTONIC, &start);
    char rx[8192];
    int brctl_cnt = 0, evt_cnt = 0;
    while (!g_stop) {
        clock_gettime(CLOCK_MONOTONIC, &now);
        double dt = (now.tv_sec - start.tv_sec) + (now.tv_nsec - start.tv_nsec) / 1e9;
        if (dt > 10.0) break;

        ssize_t n;
        if (g_brctl_mq != (mqd_t)-1 && (n = mq_receive(g_brctl_mq, rx, sizeof rx, NULL)) > 0) {
            struct brctl_mq_msg *m = (struct brctl_mq_msg *)rx;
            printf("  [rx brctl] cmd=0x%02x (%zd B) url='%s' sub='%s'\n",
                   m->cmd, n, m->url, m->sub_label);
            brctl_cnt++;
        }
        if (g_brpxy_evt_mq != (mqd_t)-1 && (n = mq_receive(g_brpxy_evt_mq, rx, sizeof rx, NULL)) > 0) {
            struct brpxy_ntf_packet *p = (struct brpxy_ntf_packet *)rx;
            printf("  [rx evt]   code=0x%02x wid=%u p3=%u p4=%u (%zd B)\n",
                   p->brpxy_code, p->window_id, p->p3, p->p4, n);
            evt_cnt++;
        }
        usleep(50000); /* 50ms poll */
    }
    printf("\n[summary] brctl=%d evt=%d\n", brctl_cnt, evt_cnt);

    /* Cleanup */
    if (g_brctl_mq     != (mqd_t)-1) mq_close(g_brctl_mq);
    if (g_brpxy_mq     != (mqd_t)-1) mq_close(g_brpxy_mq);
    if (g_brpxy_evt_mq != (mqd_t)-1) mq_close(g_brpxy_evt_mq);
    if (g_brctl_shm) munmap(g_brctl_shm, BRCTL_SHM_SIZE);

    printf("[done]\n");
    return 0;
}

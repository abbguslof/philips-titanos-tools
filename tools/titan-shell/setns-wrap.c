/* setns-wrap — enter a target pid's mount namespace, then exec a command.
 * Usage: setns-wrap <pid> <cmd> [args...]
 * Requires CAP_SYS_ADMIN (we're root on TV).
 */
#define _GNU_SOURCE
#include <fcntl.h>
#include <sched.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "usage: %s <pid> <cmd> [args...]\n", argv[0]);
        return 1;
    }
    char path[64];
    snprintf(path, sizeof path, "/proc/%s/ns/mnt", argv[1]);
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        fprintf(stderr, "open(%s): %s\n", path, strerror(errno));
        return 2;
    }
    if (setns(fd, CLONE_NEWNS) < 0) {
        fprintf(stderr, "setns: %s\n", strerror(errno));
        return 3;
    }
    close(fd);
    execvp(argv[2], &argv[2]);
    fprintf(stderr, "execvp(%s): %s\n", argv[2], strerror(errno));
    return 4;
}

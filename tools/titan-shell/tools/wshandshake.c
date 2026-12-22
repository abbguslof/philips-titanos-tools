/* wshandshake: send one WebSocket opening handshake and print the server's answer.
 * Usage: wshandshake HOST PORT PATH [ORIGIN [SUBPROTOCOL]]     (ORIGIN "-" = no Origin header)
 * Read-only: it sends no frames. Used to see which Origin the TV's JSON-RPC server accepts. */
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: %s HOST PORT PATH [ORIGIN [SUBPROTOCOL]]\n", argv[0]); return 2; }
    const char *origin = argc > 4 ? argv[4] : "-", *proto = argc > 5 ? argv[5] : NULL;
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in addr = { .sin_family = AF_INET, .sin_port = htons((unsigned short)atoi(argv[2])) };
    if (fd < 0 || inet_pton(AF_INET, argv[1], &addr.sin_addr) != 1) { perror("socket/address"); return 1; }
    struct timeval tv = { 4, 0 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    if (connect(fd, (struct sockaddr *)&addr, sizeof addr) != 0) { perror("connect"); return 1; }
    char req[1024];
    int n = snprintf(req, sizeof req,
        "GET %s HTTP/1.1\r\nHost: %s:%s\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
        "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n", argv[3], argv[1], argv[2]);
    if (strcmp(origin, "-")) n += snprintf(req + n, sizeof req - n, "Origin: %s\r\n", origin);
    if (proto) n += snprintf(req + n, sizeof req - n, "Sec-WebSocket-Protocol: %s\r\n", proto);
    n += snprintf(req + n, sizeof req - n, "\r\n");
    if (write(fd, req, (size_t)n) != n) { perror("write"); return 1; }
    char buf[1024];
    ssize_t got = read(fd, buf, sizeof buf - 1);
    if (got <= 0) { printf("no answer\n"); return 1; }
    buf[got] = 0;
    char *end = strstr(buf, "\r\n\r\n");
    if (end) *end = 0;
    for (char *p = buf; *p; p++) if (*p == '\r') *p = ' ';
    printf("%s\n", buf);
    close(fd);
    return 0;
}

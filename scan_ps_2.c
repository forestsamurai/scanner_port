#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>


struct memset {
    char ip_str[64];
    int port_start;
    int port_end;
    int timeout_ms;
};

static void scan_port(const struct sockaddr_in *base_addr, int port, int timeout_ms) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("socket");
        return;
    }

    int flags = fcntl(sock, F_GETFL, 0);
    if (flags < 0 || fcntl(sock, F_SETFL, flags | O_NONBLOCK) < 0) {
        perror("fcntl");
        close(sock);
        return;
    }

    struct sockaddr_in target = *base_addr;
    target.sin_port = htons((uint16_t)port);

    int res = connect(sock, (struct sockaddr *)&target, sizeof(target));
    if (res == 0) {
        printf("Port %d: OPEN\n", port);
    } else if (errno == EINPROGRESS) {
        fd_set wfds;
        FD_ZERO(&wfds);
        FD_SET(sock, &wfds);

        struct timeval tv;
        tv.tv_sec = timeout_ms / 1000;
        tv.tv_usec = (timeout_ms % 1000) * 1000;

        int sel = select(sock + 1, NULL, &wfds, NULL, &tv);
        if (sel == 0) {
            printf("Port %d: FILTERED / TIMEOUT\n", port);
        } else if (sel < 0) {
            perror("select");
        } else {
            int so_err = 0;
            socklen_t len = sizeof(so_err);
            if (getsockopt(sock, SOL_SOCKET, SO_ERROR, &so_err, &len) < 0) {
                perror("getsockopt");
            } else if (so_err == 0) {
                printf("Port %d: OPEN\n", port);
            } else {
                printf("Port %d: CLOSED/ERROR (%d: %s)\n", port, so_err, strerror(so_err));
            }
        }
    } else {
        int err = errno;
        printf("Port %d: error to connect (%d: %s)\n", port, err, strerror(err));
    }

    close(sock);
}

static int execute_memset(const struct memset *m) {
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;

    if (inet_pton(AF_INET, m->ip_str, &addr.sin_addr) <= 0) {
        perror("inet_pton");
        return -1;
    }

    for (int port = m->port_start; port <= m->port_end; port++) {
        scan_port(&addr, port, m->timeout_ms);
    }

    return 0;
}

int main(void) {
    struct memset m = { .timeout_ms = 200 };
    bool data_accepted = false;

    printf("ip number: ");
    if (scanf("%63s", m.ip_str) != 1) {
        return 1;
    }

    printf("port start: ");
    if (scanf("%d", &m.port_start) != 1) {
        return 1;
    }

    printf("port end: ");
    if (scanf("%d", &m.port_end) != 1) {
        return 1;
    }

    printf("timeout (ms): ");
    if (scanf("%d", &m.timeout_ms) != 1) {
        return 1;
    }

    if (m.port_start >= 1 && m.port_end <= 65535 &&
        m.port_start <= m.port_end && m.timeout_ms >= 0) {
        data_accepted = true;
    }

    if (!data_accepted) {
        fprintf(stderr, "Invalid parameters.\n");
        return 1;
    }

    return execute_memset(&m) == 0 ? 0 : 1;
}
#include "hal/ui_bridge.h"
#include <arpa/inet.h>
#include <assert.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define BRIDGE_HOST      "127.0.0.1"
#define BRIDGE_SEND_PORT 8081
#define BRIDGE_RECV_PORT 8082

static bool is_initialized = false;
static int send_fd = -1;
static int recv_fd = -1;
static struct sockaddr_in send_addr;

void ui_bridge_init(void) {
    assert(!is_initialized);

    send_fd = socket(AF_INET, SOCK_DGRAM, 0);
    memset(&send_addr, 0, sizeof(send_addr));
    send_addr.sin_family = AF_INET;
    send_addr.sin_port = htons(BRIDGE_SEND_PORT);
    inet_pton(AF_INET, BRIDGE_HOST, &send_addr.sin_addr);

    recv_fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (recv_fd >= 0) {
        int flags = fcntl(recv_fd, F_GETFL, 0);
        if (flags >= 0) {
            fcntl(recv_fd, F_SETFL, flags | O_NONBLOCK);
        }

        struct sockaddr_in recv_addr;
        memset(&recv_addr, 0, sizeof(recv_addr));
        recv_addr.sin_family = AF_INET;
        recv_addr.sin_port = htons(BRIDGE_RECV_PORT);
        inet_pton(AF_INET, BRIDGE_HOST, &recv_addr.sin_addr);

        if (bind(recv_fd, (struct sockaddr *)&recv_addr, sizeof(recv_addr)) < 0) {
            close(recv_fd);
            recv_fd = -1;
        }
    }

    is_initialized = true;
}

void ui_bridge_send_action(const char *action) {
    assert(is_initialized);
    if (!action || send_fd < 0) return;

    ssize_t sent = sendto(send_fd, action, strlen(action), 0,
                          (struct sockaddr *)&send_addr, sizeof(send_addr));
    (void)sent;
}

bool ui_bridge_receive_action(char *buffer, size_t max_len) {
    assert(is_initialized);
    if (!buffer || max_len == 0 || recv_fd < 0) return false;

    ssize_t n = recvfrom(recv_fd, buffer, max_len - 1, 0, NULL, NULL);
    if (n > 0) {
        buffer[n] = '\0';
        buffer[strcspn(buffer, "\r\n")] = '\0';
        return true;
    }
    return false;
}

void ui_bridge_cleanup(void) {
    assert(is_initialized);
    if (send_fd >= 0) {
        close(send_fd);
        send_fd = -1;
    }
    if (recv_fd >= 0) {
        close(recv_fd);
        recv_fd = -1;
    }
    is_initialized = false;
}

#include "server.h"
#include <iostream>
#include <cstdio>
#include <cstring>
#include <unistd.h>
#include <sys/time.h>
#include <fcntl.h>

int set_socket_timeout(int sockfd, int seconds) {
    struct timeval timeout;
    timeout.tv_sec = seconds;
    timeout.tv_usec = 0;

    if (setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) < 0) {
        perror("setsockopt");
        return -1;
    }
    return 0;
}

int main() {
    char c;
    scanf("%c", &c);

    int ch;
    while ((ch = getchar()) != '\n' && ch != EOF);

    if (c == 's') {
        Server server;
        server.runServer();
        getchar();

    } else if (c == 't') {
        sockaddr_in server_addr{};
        int tcp_socket = socket(AF_INET, SOCK_STREAM, 0);

        if (tcp_socket == -1) {
            perror("socket");
            return 1;
        }

        set_socket_timeout(tcp_socket, 5);

        memset(&server_addr, 0, sizeof(server_addr));
        server_addr.sin_family = AF_INET;
        server_addr.sin_port = htons(1234);
        server_addr.sin_addr.s_addr = inet_addr("127.0.0.1");

        if (connect(tcp_socket, (const sockaddr*)&server_addr, sizeof(server_addr)) == -1) {
            perror("connect");
            close(tcp_socket);
            return 1;
        }

        while (1) {
            char command[1024];
            printf("> ");
            fflush(stdout);

            if (fgets(command, sizeof(command), stdin) == NULL) {
                break;
            }

            command[strcspn(command, "\n")] = 0;

            if (strlen(command) == 0) {
                continue;
            }

            if (strcmp(command, "q") == 0) {
                break;
            }

            char send_buffer[1024];
            snprintf(send_buffer, sizeof(send_buffer), "%s\n", command);

            ssize_t sent = send(tcp_socket, send_buffer, strlen(send_buffer), 0);
            printf("Sent %zd bytes\n", sent);

            if (sent == -1) {
                perror("send");
                break;
            }
            char buffer[1024];
            ssize_t received = recv(tcp_socket, buffer, sizeof(buffer) - 1, 0);

            if (received > 0) {
                buffer[received] = '\0';
                printf("Server response: %s\n", buffer);
            } else if (received == 0) {
                printf("Server closed connection\n");
                break;
            } else {
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    printf("Timeout: No response from server after 5 seconds\n");
                } else {
                    perror("recv");
                }
                break;
            }
        }

        close(tcp_socket);
        printf("TCP client disconnected\n");

    } else if (c == 'u') {
         sockaddr_in server_addr{};
        int udp_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);

        if (udp_socket == -1) {
            perror("socket");
            return 1;
        }

        memset(&server_addr, 0, sizeof(server_addr));
        server_addr.sin_family = AF_INET;
        server_addr.sin_port = htons(1234);
        server_addr.sin_addr.s_addr = inet_addr("127.0.0.1");

        while (1) {
            char command[1024];
            printf("> ");
            fflush(stdout);

            if (fgets(command, sizeof(command), stdin) == NULL) {
                break;
            }

            command[strcspn(command, "\n")] = 0;

            if (strlen(command) == 0) {
                continue;
            }

            if (strcmp(command, "q") == 0) {
                break;
            }

            ssize_t sent = sendto(udp_socket, command, strlen(command), 0,
                                 (const sockaddr*)&server_addr, sizeof(server_addr));

            if (sent == -1) {
                perror("sendto");
                break;
            }

            char buffer[1024];
            socklen_t addr_len = sizeof(server_addr);
            ssize_t received = recvfrom(udp_socket, buffer, sizeof(buffer) - 1, 0,
                                       (sockaddr*)&server_addr, &addr_len);

            if (received > 0) {
                buffer[received] = '\0';
                printf("Server response: %s\n", buffer);
            } else if (received == -1) {
                perror("recvfrom");
                break;
            }
        }
    }

    return 0;
}

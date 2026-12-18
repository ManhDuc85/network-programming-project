// backend/client_lib.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define BUFFER_SIZE 5001

int connect_to_server(const char *server_ip, int server_port) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        return -1;
    }

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(server_port);

    if (inet_pton(AF_INET, server_ip, &server_addr.sin_addr) <= 0) {
        close(sock);
        return -2;
    }

    if (connect(sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        close(sock);
        return -3;
    }

    return sock; // Returns the distinct socket fd for this player
}

int send_message(int sock, const char *message) {
    size_t total = 0;
    size_t length = strlen(message);

    while (total < length) {
        ssize_t n = send(sock, message + total, length - total, MSG_NOSIGNAL);
        if (n <= 0) {
            return -1;
        }
        total += (size_t)n;
    }
    return 0;
}

// read character by character
ssize_t read_line(int sock, char *buffer, size_t max_len) {
    size_t count = 0;
    int too_long = 0;

    while (1) {
        char ch;
        ssize_t n = recv(sock, &ch, 1, 0);

        if (n <= 0) {
            return -1;
        }
        if (ch == '\n') {
            break;
        }

        if (!too_long) {
            if (count < max_len - 1) {
                buffer[count] = ch;
                count++;
            } 
            else {
                too_long = 1;
            }
        }
    }

    buffer[count] = '\0';
    if (too_long) {
        return -2;
    }
    return (ssize_t)count;
}

void close_connection(int sock) {
    if (sock >= 0) {
        close(sock);
    }
}
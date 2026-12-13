//client.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define BUFFER_SIZE 5001
#define MAX_USERNAME_LENGTH 30
#define MAX_PASSWORD_LENGTH 30

//read input from keyboard
int read_input(char *buffer, size_t max_len) {
    if (!fgets(buffer, max_len, stdin)) {
        return 0;
    }

    size_t len = strcspn(buffer, "\n");
    if (buffer[len] == '\0' && len == max_len - 1) {
        int ch;
        while (1) {
            ch = getchar();

            if (ch == '\n' || ch == EOF) {
                break;
            }
        }
        printf("Input is too long.\n");
        return 0;
    }

    buffer[len] = '\0';
    return 1;
}

//read character by character from server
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
                buffer[count++] = ch;
            }
            else {
                too_long = 1;
            }
        }
    }

    buffer[count] = '\0';
    if (count > 0 && buffer[count - 1] == '\r') {
        buffer[count - 1] = '\0';
    }
    if (too_long) {
        return -2;
    }
    return (ssize_t)count;
}

//send message from client to server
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

//receiver response from server and display to user
int receive_response(int sock) {
    char response[BUFFER_SIZE];
    ssize_t n = read_line(sock, response, sizeof(response));

    if (n > 0) {
        printf("Server: %s\n", response);
        return 1;
    }
    if (n == -2) {
        printf("Server response is too long\n");
    }
    else {
        printf("Connection to server was lost\n");
    }
    return 0;
}

//main
int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s IP_Address Port_Number\n", argv[0]);
        return EXIT_FAILURE;
    }
    // take ip and convert port to int
    const char *server_ip = argv[1];
    char *endptr;
    long server_port = strtol(argv[2], &endptr, 10);

    if (endptr == argv[2] || *endptr != '\0' || server_port <= 0 || server_port > 65535) {
        fprintf(stderr, "Invalid port number.\n");
        return EXIT_FAILURE;
    }

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("Socket creation failed");
        return EXIT_FAILURE;
    }

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(server_port);


    if (inet_pton(AF_INET, server_ip, &server_addr.sin_addr) <= 0) {
        fprintf(stderr, "Invalid server IP address.\n");
        close(sock);
        return EXIT_FAILURE;
    }

    if (connect(sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("Connect failed");
        close(sock);
        return EXIT_FAILURE;
    }
    printf("Connected to Chess Server (%s:%ld)\n", server_ip, server_port);

    char choice_str[32];
    char username[MAX_USERNAME_LENGTH + 2];
    char password[MAX_PASSWORD_LENGTH + 2];
    char send_buffer[BUFFER_SIZE];

    while (1) {
        printf("\nCHESS CLIENT\n");
        printf("-----\n");
        printf("1. Register\n");
        printf("2. Log in\n");
        printf("3. Log out\n");
        printf("4. Exit\n");
        printf("Select an option (1-4): ");

        if (!read_input(choice_str, sizeof(choice_str))) {
            break;
        }

        int choice = atoi(choice_str);

        /* REGISTER */
        if (choice == 1) {
            printf("Enter username: ");
            if (!read_input(username, sizeof(username))) {
                continue;
            }
            printf("Enter password: ");
            if (!read_input(password, sizeof(password))) {
                continue;
            }

            snprintf(send_buffer, sizeof(send_buffer), "REGISTER %s %s\r\n", username, password);
            if (send_message(sock, send_buffer) < 0 || !receive_response(sock)) {
                break;
            }
        }

        /* LOGIN */
        else if (choice == 2) {
            printf("Enter username: ");
            if (!read_input(username, sizeof(username))) {
                continue;
            }
            printf("Enter password: ");
            if (!read_input(password, sizeof(password))) {
                continue;
            }

            snprintf(send_buffer, sizeof(send_buffer), "LOGIN %s %s\r\n", username, password);
            if (send_message(sock, send_buffer) < 0 || !receive_response(sock)) {
                break;
            }
        }

        //logout
        else if (choice == 3) {
            snprintf(send_buffer, sizeof(send_buffer), "LOGOUT\r\n");

            if (send_message(sock, send_buffer) < 0 || !receive_response(sock)) {
                break;
            }
        }

        //exit
        else if (choice == 4) {
            printf("Exit client\n");
            break;
        }
        else {
            printf("Invalid option. Please choose 1-4.\n");
        }
    }
    close(sock);
    return EXIT_SUCCESS;
}
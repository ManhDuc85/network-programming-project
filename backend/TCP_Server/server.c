// server.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <time.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define BUFFER_SIZE 5001
#define MAX_USERNAME_LENGTH 30
#define MAX_PASSWORD_LENGTH 30
#define ACCOUNT_FILE "player_list.txt"
#define LOG_FILE "log.txt"

typedef struct player {
    char username[MAX_USERNAME_LENGTH + 2];
    char password[MAX_PASSWORD_LENGTH + 2];
    int score;
    int is_logged_in;
    int is_in_match;
    struct player *next;
} player;

player *player_list = NULL;
pthread_mutex_t player_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;

// Logging
void write_log(const char *function_name, const char *user_value, const char *result_code) {
    pthread_mutex_lock(&log_mutex);
    FILE *file = fopen(LOG_FILE, "a");
    if (file != NULL) {
        time_t now = time(NULL);
        struct tm tm_info;
        localtime_r(&now, &tm_info); // POSIX time

        char time_str[30];
        strftime(time_str, sizeof(time_str), "[%d/%m/%Y %H:%M:%S]", &tm_info);

        fprintf(file, "%s $ %s $ %s $ %s\n", time_str, function_name ? function_name : "", user_value ? user_value : "", result_code ? result_code : "");
        fflush(file);
        fclose(file);
    }
    pthread_mutex_unlock(&log_mutex);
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
    if (count > 0 && buffer[count - 1] == '\r') {
        buffer[count - 1] = '\0';
    }
    if (too_long) {
        return -2;
    }
    return (ssize_t)count;
}

// send message to client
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

// find player
player *find_player(const char *username) {
    player *curr = player_list;
    while (curr != NULL) {
        if (strcmp(curr -> username, username) == 0) {
            return curr;
        }
        curr = curr -> next;
    }
    return NULL;
}

// calculate rank based on list position (head = rank 1)
int get_player_rank(player *target) {
    int rank = 1;
    player *curr = player_list;
    while (curr != NULL) {
        if (curr == target) {
            return rank;
        }
        rank++;
        curr = curr->next;
    }
    return -1;
}

// split linked list into 2 half
player *split_list(player *head) {
    player *slow = head;
    player *fast = head->next;

    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
    }

    player *second = slow->next;
    slow->next = NULL;

    return second;
}

// merge sorted list
player *merge_lists(player *a, player *b) {
    player dummy;
    player *tail = &dummy;

    while (a != NULL && b != NULL) {
        if (a -> score >= b -> score) {
            tail -> next = a;
            a = a -> next;
        }
        else {
            tail -> next = b;
            b = b -> next;
        }
        tail = tail -> next;
    }

    if (a != NULL) {
        tail -> next = a;
    }
    else {
        tail -> next = b;
    }
    return dummy.next;
}

// Recursive Merge Sort
player *merge_sort(player *head) {
    if (head == NULL || head->next == NULL) {
        return head;
    }

    player *second = split_list(head);
    head = merge_sort(head);
    second = merge_sort(second);
    return merge_lists(head, second);
}

/* Update leaderboard */
void update_leaderboard() {
    player_list = merge_sort(player_list);
}

// load account from .txt
void load_accounts() {
    FILE *file = fopen(ACCOUNT_FILE, "r");
    if (file == NULL) {
        perror("Cannot open account file");
        exit(EXIT_FAILURE);
    }

    char username[MAX_USERNAME_LENGTH + 1];
    char password[MAX_PASSWORD_LENGTH + 1];
    int score;

    while (fscanf(file, "%30s %30s %d", username, password, &score) == 3) {
        player *new_player = malloc(sizeof(player));
        if (new_player == NULL) {
            perror("Memory allocation failed");
            fclose(file);
            exit(EXIT_FAILURE);
        }

        strcpy(new_player -> username, username);
        strcpy(new_player -> password, password);
        new_player -> score = score;
        new_player -> is_logged_in = -1;
        new_player -> is_in_match = 0;
        new_player -> next = player_list;
        player_list = new_player;
    }

    fclose(file);
    update_leaderboard();
    printf("Accounts loaded successfully.\n");
}

// register player
int register_player(const char *username, const char *password, int score) {
    player *new_player = malloc(sizeof(player));
    if (new_player == NULL) {
        return 0;
    }

    strcpy(new_player -> username, username);
    strcpy(new_player -> password, password);
    new_player -> score = score;
    new_player -> is_logged_in = -1;
    new_player -> is_in_match = 0;
    new_player -> next = NULL;

    FILE *file = fopen(ACCOUNT_FILE, "a");
    if (file == NULL) {
        free(new_player);
        return 0;
    }
    fprintf(file, "%s %s %d\n", username, password, score);
    fclose(file);

    new_player -> next = player_list;
    player_list = new_player;
    update_leaderboard();
    return 1;
}

/* Handle one connected client */
void *handle_client(void *arg) {
    int client_sock = *(int *)arg;
    free(arg);

    char buffer[BUFFER_SIZE];
    char response[BUFFER_SIZE + 20];
    player *logged_in_player = NULL;
    printf("Client connected\n");

    while (1) {
        ssize_t n = read_line(client_sock, buffer, sizeof(buffer));
        if (n == 0) {
            printf("Client sent an empty request\n");
            continue;
        }
        else if (n == -1) {
            printf("Client disconnected\n");
            break;
        }
        else if (n == -2) {
            printf("Client request is too long\n");
            write_log("REQUEST", "Request too long", "-ERR");
            continue;
        }

        char command[20];
        if (sscanf(buffer, "%19s", command) != 1) {
            write_log("UNKNOWN", buffer, "-ERR");
            send_message(client_sock, "010 Failure Unknown or invalid command\r\n");
            continue;
        }

        // REGISTER
        if (strcmp(command, "REGISTER") == 0) {
            char username[MAX_USERNAME_LENGTH + 1];
            char password[MAX_PASSWORD_LENGTH + 1];
            int score = 500;
            int count = sscanf(buffer, "%19s %30s %30s", command, username, password);
            if (count != 3) {
                write_log("REGISTER", buffer, "-ERR");
                send_message(client_sock, "010 Failure Unknown or invalid command\r\n");
                continue;
            }

            pthread_mutex_lock(&player_mutex);
            if (find_player(username) != NULL) {
                pthread_mutex_unlock(&player_mutex);
                write_log("REGISTER", username, "-ERR");
                send_message(client_sock, "110 Failure Username already exist\r\n");
                continue;
            }
            if (!register_player(username, password, score)) {
                pthread_mutex_unlock(&player_mutex);
                write_log("REGISTER", username, "-ERR");
                send_message(client_sock, "111 Failure Registration failed\r\n");
                continue;
            }

            pthread_mutex_unlock(&player_mutex);
            write_log("REGISTER", username, "+OK");
            send_message(client_sock, "100 Success Registration successful\r\n");
        }

        // LOGIN
        else if (strcmp(command, "LOGIN") == 0) {
            char username[MAX_USERNAME_LENGTH + 1];
            char password[MAX_PASSWORD_LENGTH + 1];
            int count = sscanf(buffer, "%19s %30s %30s", command, username, password);
            if (count != 3) {
                write_log("LOGIN", buffer, "-ERR");
                send_message(client_sock, "010 Failure Unknown or invalid command\r\n");
                continue;
            }

            pthread_mutex_lock(&player_mutex);
            player *curr = find_player(username);
            if (curr == NULL) {
                pthread_mutex_unlock(&player_mutex);
                write_log("LOGIN", username, "-ERR");
                send_message(client_sock, "013 Failure Account does not exist\r\n");
                continue;
            }
            if (strcmp(curr -> password, password) != 0) {
                pthread_mutex_unlock(&player_mutex);
                write_log("LOGIN", username, "-ERR");
                send_message(client_sock, "112 Failure Incorrect password\r\n");
                continue;
            }
            if (logged_in_player != NULL && curr -> is_logged_in == client_sock) {
                pthread_mutex_unlock(&player_mutex);
                write_log("LOGIN", username, "-ERR");
                send_message(client_sock, "012 Failure Account already logged in\r\n");
                continue;
            }
            if (curr -> is_logged_in != -1 && curr -> is_logged_in != client_sock) {
                pthread_mutex_unlock(&player_mutex);
                write_log("LOGIN", username, "-ERR");
                send_message(client_sock, "113 Failure Account already logged in on a different session\r\n");
                continue;
            }

            curr -> is_logged_in = client_sock;
            logged_in_player = curr;
            int rank = get_player_rank(curr);
            int score = curr -> score;
            pthread_mutex_unlock(&player_mutex);

            write_log("LOGIN", username, "+OK");
            snprintf(response, sizeof(response), "101 Success Login successful %d %d\r\n", score, rank);
            send_message(client_sock, response);
        }

        // LOGOUT
        else if (strcmp(command, "LOGOUT") == 0) {
            pthread_mutex_lock(&player_mutex);
            if (logged_in_player == NULL) {
                pthread_mutex_unlock(&player_mutex);
                write_log("LOGOUT", "", "-ERR");
                send_message(client_sock, "011 Failure Client not logged in\r\n");
                continue;
            }

            char logged_out_user[MAX_USERNAME_LENGTH + 1];
            strcpy(logged_out_user, logged_in_player->username);

            logged_in_player -> is_logged_in = -1;
            logged_in_player = NULL;
            pthread_mutex_unlock(&player_mutex);

            write_log("LOGOUT", logged_out_user, "+OK");
            send_message(client_sock, "102 Success Logout successful\r\n");
        }

        // GET_PLAYERS
        else if (strcmp(command, "GET_PLAYERS") == 0) {
            pthread_mutex_lock(&player_mutex);
            if (logged_in_player == NULL) {
                pthread_mutex_unlock(&player_mutex);
                write_log("GET_PLAYERS", "", "-ERR");
                send_message(client_sock, "011 Failure Client not logged in\r\n");
                continue;
            }

            int my_rank = get_player_rank(logged_in_player);
            char requester[MAX_USERNAME_LENGTH + 1];
            strcpy(requester, logged_in_player->username);

            char payload[BUFFER_SIZE];
            payload[0] = '\0';
            int first = 1;

            int rank = 1;
            player *curr = player_list;
            while (curr != NULL) {
                // 10 ranks up and 10 ranks down (max 21 players total)
                if ((rank >= my_rank - 10) && (rank <= my_rank + 10)) {
                    char entry[128];
                    snprintf(entry, sizeof(entry), "%s%s,%d,%d", first ? "" : ";", curr->username, rank, curr->score);

                    // Ensure we do not overflow payload buffer
                    if (strlen(payload) + strlen(entry) < sizeof(payload) - 1) {
                        strcat(payload, entry);
                        first = 0;
                    }
                }
                rank++;
                curr = curr->next;
            }

            pthread_mutex_unlock(&player_mutex);

            write_log("GET_PLAYERS", requester, "+OK");
            snprintf(response, sizeof(response), "200 Success %s\r\n", payload);
            send_message(client_sock, response);
        }
        else {
            write_log("UNKNOWN", command, "-ERR");
            send_message(client_sock, "010 Failure Unknown or invalid command\r\n");
        }
    }

    // Client disconnected abruptly
    pthread_mutex_lock(&player_mutex);
    if (logged_in_player != NULL) {
        write_log("DISCONNECT", logged_in_player->username, "+OK");
        logged_in_player -> is_logged_in = -1;
        logged_in_player -> is_in_match = 0;
        logged_in_player = NULL;
    }
    pthread_mutex_unlock(&player_mutex);

    close(client_sock);
    return NULL;
}

// main
int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s Port_Number\n", argv[0]);
        return EXIT_FAILURE;
    }

    char *endptr;
    long port = strtol(argv[1], &endptr, 10);
    if (endptr == argv[1] || *endptr != '\0' || port <= 0 || port > 65535) {
        fprintf(stderr, "Invalid port number.\n");
        return EXIT_FAILURE;
    }

    load_accounts();
    int server_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (server_sock < 0) {
        perror("Socket creation failed");
        return EXIT_FAILURE;
    }

    int opt = 1;
    setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(port);

    if (bind(server_sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("Bind failed");
        close(server_sock);
        return EXIT_FAILURE;
    }

    if (listen(server_sock, 10) < 0) {
        perror("Listen failed");
        close(server_sock);
        return EXIT_FAILURE;
    }
    printf("Chess Server running on port %ld\n", port);
    while (1) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);

        int client_sock = accept(server_sock, (struct sockaddr *)&client_addr, &client_len);
        if (client_sock < 0) {
            perror("Accept failed");
            continue;
        }

        int *new_sock = malloc(sizeof(int));
        if (new_sock == NULL) {
            close(client_sock);
            continue;
        }

        *new_sock = client_sock;
        pthread_t thread_id;
        if (pthread_create(&thread_id, NULL, handle_client, new_sock) != 0) {
            perror("Thread creation failed");
            free(new_sock);
            close(client_sock);
            continue;
        }
        pthread_detach(thread_id);
    }
    close(server_sock);
    return EXIT_SUCCESS;
}
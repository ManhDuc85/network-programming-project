// backend/TCP_Client/client.c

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
#include <sys/stat.h>

#define BUFFER_SIZE 5001
#define RESPONSE_TIMEOUT 30

// Node structure for holding queued protocol messages
typedef struct Message {
    char data[BUFFER_SIZE];
    struct Message *next;
} Message;

// FIFO queue structure for tracking incoming messages
typedef struct {
    Message *head;
    Message *tail;
} Queue;

// Represents an active client connection and its background receiver thread
typedef struct Connection {
    int sock;
    int running;

    pthread_t receiver_thread;

    // Separate queues for routing response types
    Queue success_queue;
    Queue failure_queue;
    Queue push_queue;

    // Mutex and condition variable for thread-safe access and waiting
    pthread_mutex_t mutex;
    pthread_cond_t condition;

    struct Connection *next;
} Connection;

// Linked list head and mutex for tracking active connections
static Connection *connections = NULL;
static pthread_mutex_t connections_mutex = PTHREAD_MUTEX_INITIALIZER;

// Creates a TCP socket and establishes a connection to the server
int connect_to_server(const char *server_ip, int server_port) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) return -1;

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

    return sock;
}

// Sends full message buffer over the socket, handling partial writes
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

// Reads stream byte-by-byte until a newline character is encountered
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

// Reads exactly `file_size` bytes into `match-log/<base_filename>`.
static int recv_file_exact(int sock, const char *filename, long file_size) {
    if (file_size <= 0) return 0;

    // Strip directory paths to prevent path traversal
    const char *base = strrchr(filename, '/');
    const char *safe_name = (base != NULL) ? base + 1 : filename;

    const char *log_dir = "match-log";
    mkdir(log_dir, 0755);

    char save_path[256];
    snprintf(save_path, sizeof(save_path), "%s/%s", log_dir, safe_name);

    FILE *fp = fopen(save_path, "wb");
    char chunk[1024];
    long remaining = file_size;

    // Receive until all specified bytes are written
    while (remaining > 0) {
        size_t to_read = (remaining < (long)sizeof(chunk)) ? (size_t)remaining : sizeof(chunk);
        ssize_t n = recv(sock, chunk, to_read, 0);
        if (n <= 0) {
            if (fp != NULL) fclose(fp);
            return -1;
        }
        if (fp != NULL) {
            fwrite(chunk, 1, (size_t)n, fp);
        }
        remaining -= (long)n;
    }

    if (fp != NULL) fclose(fp);
    return 0;
}

// Adds a message to the end of the queue
static void enqueue(Queue *queue, const char *message) {
    Message *node = malloc(sizeof(Message));

    if (node == NULL) {
        return;
    }

    strncpy(node->data, message, BUFFER_SIZE - 1);
    node->data[BUFFER_SIZE - 1] = '\0';
    node->next = NULL;

    if (queue->tail == NULL) {
        queue->head = node;
        queue->tail = node;
    } else {
        queue->tail->next = node;
        queue->tail = node;
    }
}

// Retrieves and removes the front message from the queue
static int dequeue(Queue *queue, char *buffer, size_t max_len) {
    if (queue->head == NULL) {
        return 0;
    }

    Message *node = queue->head;
    queue->head = node->next;

    if (queue->head == NULL) {
        queue->tail = NULL;
    }

    size_t length = strlen(node->data);

    if (length >= max_len) {
        free(node);
        return -2;
    }

    strcpy(buffer, node->data);

    free(node);

    return (int)length;
}

// Frees all messages in the queue
static void clear_queue(Queue *queue) {
    Message *current = queue->head;

    while (current != NULL) {
        Message *next = current->next;
        free(current);
        current = next;
    }

    queue->head = NULL;
    queue->tail = NULL;
}

// Finds the connection context matching the socket descriptor
static Connection *find_connection(int sock) {
    pthread_mutex_lock(&connections_mutex);

    Connection *current = connections;

    while (current != NULL) {
        if (current->sock == sock) {
            pthread_mutex_unlock(&connections_mutex);
            return current;
        }

        current = current->next;
    }

    pthread_mutex_unlock(&connections_mutex);

    return NULL;
}

// Checks if the status code indicates a successful command execution
static int is_success_code(const char *code) {
    return strcmp(code, "100") == 0 ||
           strcmp(code, "101") == 0 ||
           strcmp(code, "102") == 0 ||
           strcmp(code, "200") == 0 ||
           strcmp(code, "201") == 0 ||
           strcmp(code, "202") == 0 ||
           strcmp(code, "203") == 0 ||
           strcmp(code, "204") == 0 ||
           strcmp(code, "300") == 0 ||
           strcmp(code, "301") == 0;
}

// Checks if the status code indicates an error or failure
static int is_failure_code(const char *code) {
    return strcmp(code, "010") == 0 ||
           strcmp(code, "011") == 0 ||
           strcmp(code, "012") == 0 ||
           strcmp(code, "013") == 0 ||
           strcmp(code, "014") == 0 ||
           strcmp(code, "015") == 0 ||
           strcmp(code, "016") == 0 ||
           strcmp(code, "110") == 0 ||
           strcmp(code, "111") == 0 ||
           strcmp(code, "112") == 0 ||
           strcmp(code, "113") == 0 ||
           strcmp(code, "211") == 0 ||
           strcmp(code, "212") == 0 ||
           strcmp(code, "213") == 0 ||
           strcmp(code, "310") == 0 ||
           strcmp(code, "311") == 0;
}

// Checks if the status code represents an asynchronous server push notification
static int is_push_code(const char *code) {
    return strcmp(code, "221") == 0 ||
           strcmp(code, "222") == 0 ||
           strcmp(code, "223") == 0 ||
           strcmp(code, "320") == 0 ||
           strcmp(code, "321") == 0 ||
           strcmp(code, "420") == 0;
}

// Background thread loop continuously reading server messages and dispatching to queues
static void *receiver_thread_function(void *arg) {
    Connection *connection = (Connection *)arg;

    char buffer[BUFFER_SIZE];

    while (connection->running) {
        ssize_t bytes_read = read_line(connection->sock, buffer, sizeof(buffer));
        if (bytes_read == -2) {
            continue;
        }

        // Connection closed or broken
        if (bytes_read <= 0) {
            pthread_mutex_lock(&connection->mutex);
            connection->running = 0;
            pthread_cond_broadcast(&connection->condition);
            pthread_mutex_unlock(&connection->mutex);
            break;
        }

        // Drain the size line and raw match log bytes before enqueueing the 420 push notification
        if (strncmp(buffer, "420 ", 4) == 0) {
            char filename[128];
            // 420 Server Push <white> <black> <result> <reason> <score> <match_id.txt>
            // <file_size>
            // <raw bytes>
            if (sscanf(buffer, "420 Server Push %*s %*s %*s %*s %*d %127s", filename) == 1) {
                char size_line[64];
                if (read_line(connection->sock, size_line, sizeof(size_line)) <= 0) {
                    pthread_mutex_lock(&connection->mutex);
                    connection->running = 0;
                    pthread_cond_broadcast(&connection->condition);
                    pthread_mutex_unlock(&connection->mutex);
                    break;
                }

                long file_size = strtol(size_line, NULL, 10);
                if (file_size > 0 && recv_file_exact(connection->sock, filename, file_size) < 0) {
                    pthread_mutex_lock(&connection->mutex);
                    connection->running = 0;
                    pthread_cond_broadcast(&connection->condition);
                    pthread_mutex_unlock(&connection->mutex);
                    break;
                }
            }
        }

        if (strlen(buffer) < 3) {
            continue;
        }

        // Extract 3-digit status code prefix
        char code[4];
        memcpy(code, buffer, 3);
        code[3] = '\0';

        pthread_mutex_lock(&connection->mutex);

        // Route message to appropriate queue based on code classification
        if (is_success_code(code)) {
            enqueue(&connection->success_queue, buffer);
        } else if (is_failure_code(code)) {
            enqueue(&connection->failure_queue, buffer);
        } else if (is_push_code(code)) {
            enqueue(&connection->push_queue, buffer);
        } else {
            enqueue(&connection->failure_queue, buffer);
        }

        // Signal any thread waiting for a response
        pthread_cond_broadcast(&connection->condition);

        pthread_mutex_unlock(&connection->mutex);
    }

    return NULL;
}

// Initializes the connection context and launches the background receiver thread
int start_receiver(int sock) {
    Connection *connection = calloc(1, sizeof(Connection));

    if (connection == NULL) {
        return -1;
    }

    connection->sock = sock;
    connection->running = 1;

    pthread_mutex_init(&connection->mutex, NULL);
    pthread_cond_init(&connection->condition, NULL);

    pthread_mutex_lock(&connections_mutex);

    connection->next = connections;
    connections = connection;

    pthread_mutex_unlock(&connections_mutex);

    if (pthread_create(
            &connection->receiver_thread,
            NULL,
            receiver_thread_function,
            connection
        ) != 0) {

        pthread_mutex_lock(&connections_mutex);

        connections = connection->next;

        pthread_mutex_unlock(&connections_mutex);

        pthread_mutex_destroy(&connection->mutex);
        pthread_cond_destroy(&connection->condition);

        free(connection);

        return -2;
    }

    return 0;
}

// Blocks until a command response arrives in success or failure queue, or timeout occurs
int get_response(int sock, char *buffer, size_t max_len) {
    Connection *connection = find_connection(sock);

    if (connection == NULL) {
        return -1;
    }

    // Set timeout deadline
    struct timespec deadline;

    clock_gettime(CLOCK_REALTIME, &deadline);
    deadline.tv_sec += RESPONSE_TIMEOUT;

    pthread_mutex_lock(&connection->mutex);

    // Wait until response arrives or condition timeout
    while (connection->success_queue.head == NULL && connection->failure_queue.head == NULL && connection->running) {
        int result = pthread_cond_timedwait(
            &connection->condition,
            &connection->mutex,
            &deadline
        );

        if (result != 0) {
            pthread_mutex_unlock(&connection->mutex);
            return -1;
        }
    }

    // Dequeue success response first, otherwise check failure queue
    int result = dequeue(
        &connection->success_queue,
        buffer,
        max_len
    );

    if (result == 0) {
        result = dequeue(
            &connection->failure_queue,
            buffer,
            max_len
        );
    }

    pthread_mutex_unlock(&connection->mutex);

    return result;
}

// Non-blocking retrieval of any pending server push notification
int get_server_push(int sock, char *buffer, size_t max_len) {
    Connection *connection = find_connection(sock);

    if (connection == NULL) {
        return -1;
    }

    pthread_mutex_lock(&connection->mutex);

    int result = dequeue(
        &connection->push_queue,
        buffer,
        max_len
    );

    pthread_mutex_unlock(&connection->mutex);

    return result;
}

// Cleanly tears down connection context, stops receiver thread, and closes socket
void close_connection(int sock) {
    if (sock < 0) {
        return;
    }

    pthread_mutex_lock(&connections_mutex);

    Connection **current = &connections;

    // Search and unlink from the connection list
    while (*current != NULL) {
        if ((*current)->sock == sock) {
            Connection *connection = *current;

            *current = connection->next;

            pthread_mutex_unlock(&connections_mutex);

            // Signal thread to stop
            pthread_mutex_lock(&connection->mutex);

            connection->running = 0;

            pthread_cond_broadcast(&connection->condition);

            pthread_mutex_unlock(&connection->mutex);

            // Unblock any pending recv calls on socket
            shutdown(sock, SHUT_RDWR);

            pthread_join(connection->receiver_thread, NULL);

            close(sock);

            // Free allocated resources
            clear_queue(&connection->success_queue);
            clear_queue(&connection->failure_queue);
            clear_queue(&connection->push_queue);

            pthread_mutex_destroy(&connection->mutex);
            pthread_cond_destroy(&connection->condition);

            free(connection);

            return;
        }

        current = &(*current)->next;
    }

    pthread_mutex_unlock(&connections_mutex);
    close(sock);
}
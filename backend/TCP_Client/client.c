// backend/client_lib.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>
#include <pthread.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/stat.h>

#define BUFFER_SIZE 5001
#define MAX_QUEUE 64
#define MAX_CONNECTIONS 128

typedef struct {
    char items[MAX_QUEUE][BUFFER_SIZE];
    int head;
    int tail;
    int count;
} LineQueue;

typedef struct {
    int in_use;
    int sock;
    int closed;
    LineQueue resp_queue;
    LineQueue push_queue;
    pthread_mutex_t queue_mutex;
    pthread_cond_t resp_cond;
    pthread_mutex_t cmd_mutex;
} ConnectionState;

static ConnectionState connections[MAX_CONNECTIONS];
static pthread_mutex_t table_mutex = PTHREAD_MUTEX_INITIALIZER;

static int is_push_message(const char *line) {
    // Middle digit '2'
    return (strlen(line) >= 3 &&
            isdigit((unsigned char)line[0]) &&
            line[1] == '2' &&
            isdigit((unsigned char)line[2]));
}

static void enqueue_line(LineQueue *q, const char *line) {
    if (q->count >= MAX_QUEUE) return;
    strncpy(q->items[q->tail], line, BUFFER_SIZE - 1);
    q->items[q->tail][BUFFER_SIZE - 1] = '\0';
    q->tail = (q->tail + 1) % MAX_QUEUE;
    q->count++;
}

static int dequeue_line(LineQueue *q, char *out, size_t max_len) {
    if (q->count == 0) return 0;
    strncpy(out, q->items[q->head], max_len - 1);
    out[max_len - 1] = '\0';
    q->head = (q->head + 1) % MAX_QUEUE;
    q->count--;
    return 1;
}

static ConnectionState *find_conn(int sock) {
    pthread_mutex_lock(&table_mutex);
    for (int i = 0; i < MAX_CONNECTIONS; i++) {
        if (connections[i].in_use && connections[i].sock == sock) {
            ConnectionState *conn = &connections[i];
            pthread_mutex_unlock(&table_mutex);
            return conn;
        }
    }
    pthread_mutex_unlock(&table_mutex);
    return NULL;
}

static ConnectionState *alloc_conn(int sock) {
    pthread_mutex_lock(&table_mutex);
    for (int i = 0; i < MAX_CONNECTIONS; i++) {
        if (!connections[i].in_use) {
            ConnectionState *conn = &connections[i];
            conn->in_use = 1;
            conn->sock = sock;
            conn->closed = 0;
            conn->resp_queue.head = conn->resp_queue.tail = conn->resp_queue.count = 0;
            conn->push_queue.head = conn->push_queue.tail = conn->push_queue.count = 0;
            pthread_mutex_init(&conn->queue_mutex, NULL);
            pthread_cond_init(&conn->resp_cond, NULL);
            pthread_mutex_init(&conn->cmd_mutex, NULL);
            pthread_mutex_unlock(&table_mutex);
            return conn;
        }
    }
    pthread_mutex_unlock(&table_mutex);
    return NULL;
}

static int send_all(int sock, const char *message) {
    size_t total = 0;
    size_t length = strlen(message);

    while (total < length) {
        ssize_t n = send(sock, message + total, length - total, MSG_NOSIGNAL);
        if (n <= 0) return -1;
        total += (size_t)n;
    }
    return 0;
}

static ssize_t read_line_raw(int sock, char *buffer, size_t max_len) {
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

// Reads exactly `file_size` bytes into `filename`.
// First drains any bytes already sitting in the reader's buffer (buf + *buf_pos),
// then calls recv() directly on `sock` for the remainder.
static int recv_file_exact(int sock, const char *filename, long file_size) {
    if (file_size <= 0) return 0;

    // Strip any path prefix so only the base filename (e.g., "1.txt") is saved
    const char *base = strrchr(filename, '/');
    const char *safe_name = (base != NULL) ? base + 1 : filename;

    const char *log_dir = "match-log";
    mkdir(log_dir, 0755);

    char save_path[256];
    snprintf(save_path, sizeof(save_path), "%s/%s", log_dir, safe_name);

    FILE *fp = fopen(save_path, "wb");
    char chunk[1024];
    long remaining = file_size;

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

static void *reader_thread(void *arg) {
    ConnectionState *conn = (ConnectionState *)arg;
    char line[BUFFER_SIZE];

    while (1) {
        ssize_t n = read_line_raw(conn->sock, line, sizeof(line));
        if (n <= 0) {
            pthread_mutex_lock(&conn->queue_mutex);
            conn->closed = 1;
            pthread_cond_broadcast(&conn->resp_cond);
            pthread_mutex_unlock(&conn->queue_mutex);
            break;
        }

        // Drain the size line and raw match log bytes before enqueueing the 420 push notification
        if (strncmp(line, "420 ", 4) == 0) {
            char filename[128];
            //   420 Server Push <white> <black> <result> <reason> <score> <match_id.txt>
            //   <file_size>
            //   <raw bytes>
            if (sscanf(line, "420 Server Push %*s %*s %*s %*s %*d %127s", filename) == 1) {
                char size_line[64];
                if (read_line_raw(conn->sock, size_line, sizeof(size_line)) <= 0) {
                    pthread_mutex_lock(&conn->queue_mutex);
                    conn->closed = 1;
                    pthread_cond_broadcast(&conn->resp_cond);
                    pthread_mutex_unlock(&conn->queue_mutex);
                    break;
                }

                long file_size = strtol(size_line, NULL, 10);
                if (file_size > 0 && recv_file_exact(conn->sock, filename, file_size) < 0) {
                    pthread_mutex_lock(&conn->queue_mutex);
                    conn->closed = 1;
                    pthread_cond_broadcast(&conn->resp_cond);
                    pthread_mutex_unlock(&conn->queue_mutex);
                    break;
                }
            }
        }

        pthread_mutex_lock(&conn->queue_mutex);
        if (is_push_message(line)) {
            enqueue_line(&conn->push_queue, line);
        } else {
            enqueue_line(&conn->resp_queue, line);
            pthread_cond_signal(&conn->resp_cond);
        }
        pthread_mutex_unlock(&conn->queue_mutex);
    }

    // Release slot when reader exits
    pthread_mutex_lock(&table_mutex);
    conn->in_use = 0;
    conn->sock = -1;
    pthread_mutex_unlock(&table_mutex);
    return NULL;
}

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

    ConnectionState *conn = alloc_conn(sock);
    if (conn == NULL) {
        close(sock);
        return -4;
    }

    pthread_t tid;
    if (pthread_create(&tid, NULL, reader_thread, conn) != 0) {
        pthread_mutex_lock(&table_mutex);
        conn->in_use = 0;
        conn->sock = -1;
        pthread_mutex_unlock(&table_mutex);
        close(sock);
        return -5;
    }
    pthread_detach(tid);

    return sock;
}

// Sends a command and waits strictly for the next non-push reply.
// Returns length of reply (> 0), or -1 on disconnect/error.
ssize_t send_command(int sock, const char *message, char *out_buf, size_t max_len) {
    ConnectionState *conn = find_conn(sock);
    if (conn == NULL) return -1;

    pthread_mutex_lock(&conn->cmd_mutex);

    if (send_all(sock, message) < 0) {
        pthread_mutex_unlock(&conn->cmd_mutex);
        return -1;
    }

    pthread_mutex_lock(&conn->queue_mutex);
    while (conn->resp_queue.count == 0 && !conn->closed) {
        pthread_cond_wait(&conn->resp_cond, &conn->queue_mutex);
    }

    if (conn->resp_queue.count == 0) {
        pthread_mutex_unlock(&conn->queue_mutex);
        pthread_mutex_unlock(&conn->cmd_mutex);
        return -1;
    }

    dequeue_line(&conn->resp_queue, out_buf, max_len);
    pthread_mutex_unlock(&conn->queue_mutex);
    pthread_mutex_unlock(&conn->cmd_mutex);

    return (ssize_t)strlen(out_buf);
}

// Non-blocking: pops the next async push message for this socket.
// Returns length of push (> 0), or 0 if push_queue is empty, or -1 if disconnected.
ssize_t pop_push_message(int sock, char *out_buf, size_t max_len) {
    ConnectionState *conn = find_conn(sock);
    if (conn == NULL) return -1;

    pthread_mutex_lock(&conn->queue_mutex);
    if (dequeue_line(&conn->push_queue, out_buf, max_len)) {
        pthread_mutex_unlock(&conn->queue_mutex);
        return (ssize_t)strlen(out_buf);
    }
    int is_closed = conn->closed;
    pthread_mutex_unlock(&conn->queue_mutex);

    return is_closed ? -1 : 0;
}

void close_connection(int sock) {
    if (sock >= 0) {
        shutdown(sock, SHUT_RDWR); // Wakes reader_thread's recv()
        close(sock);
    }
}
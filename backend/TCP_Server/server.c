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
#include <ctype.h>
#include <stdbool.h>

#define BUFFER_SIZE 5001
#define MAX_USERNAME_LENGTH 30
#define MAX_PASSWORD_LENGTH 30
#define MAX_CHALLENGES 999
#define ACCOUNT_FILE "player_list.txt"
#define LOG_FILE "log.txt"
#define CHALLENGE_TTL_SEC 600 // 10 minutes
#define MAX_MOVES 512

typedef struct {
    char challenger[MAX_USERNAME_LENGTH + 2];
    time_t created_at;
} ChallengeInvite;

typedef struct player {
    char username[MAX_USERNAME_LENGTH + 2];
    char password[MAX_PASSWORD_LENGTH + 2];
    int score;
    int is_logged_in;
    bool is_in_match;
    int current_matchId;
    ChallengeInvite incoming_challenges[MAX_CHALLENGES];
    int incoming_count;
    struct player *next;
} player;

typedef struct {
    char from_to[10];
} MoveRecord;

typedef struct {
    char list[MAX_MOVES][5]; // e.g., "e2e4\0" (4 chars + null terminator)
    int count;
} MoveList;

typedef struct {
    char squares[8][8]; // 'P','N','B','R','Q','K' (white), 'p','n','b','r','q','k' (black), '.' (empty)
} chessboard;

typedef struct match {
    int match_id;
    char white_user[MAX_USERNAME_LENGTH + 2];
    char black_user[MAX_USERNAME_LENGTH + 2];
    int is_white_turn; // 1 = white's turn, 0 = black's turn
    chessboard currentboard;
    MoveRecord moves[MAX_MOVES];
    MoveList valid_moves;
    int move_count;
    struct match *next;
} match;

player *player_list = NULL;
pthread_mutex_t player_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;

match *match_list = NULL;
int next_match_id = 1;

// Initialize the starting chessboard
void init_chessboard(chessboard *board) {
    const char *start[8] = {
        "rnbqkbnr",
        "pppppppp",
        "........",
        "........",
        "........",
        "........",
        "PPPPPPPP",
        "RNBQKBNR"
    };
    for (int r = 0; r < 8; r++) {
        for (int c = 0; c < 8; c++) {
            board->squares[r][c] = start[r][c];
        }
    }
}

// Find a match by its ID
match *find_match_by_id(int match_id) {
    match *curr = match_list;
    while (curr != NULL) {
        if (curr->match_id == match_id) {
            return curr;
        }
        curr = curr->next;
    }
    return NULL;
}

// Remove a match from the list and free its memory
void remove_match(int match_id) {
    match **pp = &match_list;
    while (*pp != NULL) {
        if ((*pp)->match_id == match_id) {
            match *to_free = *pp;
            *pp = (*pp)->next;
            free(to_free);
            return;
        }
        pp = &(*pp)->next;
    }
}

// Record a move in the match's move history
void record_move(match *m, const char *from, const char *to) {
    if (m->move_count >= MAX_MOVES) return;
    MoveRecord *rec = &m->moves[m->move_count];
    snprintf(rec->from_to, sizeof(rec->from_to), "%s -> %s", from, to);
    m->move_count++;
}

// Check if (row, col) is inside the 8x8 board
int in_bounds(int row, int col) {
    return row >= 0 && row < 8 && col >= 0 && col < 8;
}

// Return 1 (White), 0 (Black), or -1 (empty)
int get_piece_side(char piece) {
    if (piece == '.') return -1;
    return (piece >= 'A' && piece <= 'Z') ? 1 : 0;
}

// Convert (from_row, from_col) -> (to_row, to_col) into "e2e4" and append to MoveList
void add_move_to_list(MoveList *out, int from_row, int from_col, int to_row, int to_col) {
    char *slot = out->list[out->count];
    slot[0] = (char)('a' + from_col);
    slot[1] = (char)('8' - from_row);
    slot[2] = (char)('a' + to_col);
    slot[3] = (char)('8' - to_row);
    slot[4] = '\0';
    out->count++;
}

// Pawn valid moves: 1 step forward, 2 steps from start rank, diagonal captures
void get_pawn_valid_moves(const chessboard *board, int row, int col, int side, MoveList *out) {
    int dir = (side == 1) ? -1 : 1;       // White moves up (row decreases), Black moves down
    int start_row = (side == 1) ? 6 : 1;  // Rank 2 for White, Rank 7 for Black

    // 1. Forward 1 square
    int one_row = row + dir;
    if (in_bounds(one_row, col) && board->squares[one_row][col] == '.') {
        add_move_to_list(out, row, col, one_row, col);

        // 2. Forward 2 squares (only if starting rank and path is clear)
        int two_row = row + 2 * dir;
        if (row == start_row && board->squares[two_row][col] == '.') {
            add_move_to_list(out, row, col, two_row, col);
        }
    }

    // 3. Diagonal captures (left and right)
    int cap_cols[2] = { col - 1, col + 1 };
    for (int i = 0; i < 2; i++) {
        int nc = cap_cols[i];
        if (in_bounds(one_row, nc)) {
            char target = board->squares[one_row][nc];
            if (target != '.' && get_piece_side(target) == !side) {
                add_move_to_list(out, row, col, one_row, nc);
            }
        }
    }
}

// Dispatch to piece-specific move generator
void get_valid_moves(const chessboard *board, int row, int col, int side, MoveList *out) {
    char piece_type = (char)toupper((unsigned char)board->squares[row][col]); // Turn to uppercase

    switch (piece_type) {
        case 'P':
            get_pawn_valid_moves(board, row, col, side, out);
            break;
        case 'N':
            // TODO: get_knight_valid_moves(board, row, col, side, out);
            break;
        case 'B':
            // TODO: get_bishop_valid_moves(board, row, col, side, out);
            break;
        case 'R':
            // TODO: get_rook_valid_moves(board, row, col, side, out);
            break;
        case 'Q':
            // TODO: get_queen_valid_moves(board, row, col, side, out);
            break;
        case 'K':
            // TODO: get_king_valid_moves(board, row, col, side, out);
            break;
        default:
            break;
    }
}

// Loop through all 64 squares and collect valid moves for is_white_turn
int get_all_valid_moves(const chessboard *board, int is_white_turn, MoveList *out) {
    out->count = 0;

    for (int row = 0; row < 8; row++) {
        for (int col = 0; col < 8; col++) {
            char piece = board->squares[row][col];
            if (piece != '.' && get_piece_side(piece) == is_white_turn) {
                get_valid_moves(board, row, col, is_white_turn, out);
            }
        }
    }

    return out->count;
}

int is_move_in_list(const MoveList *legal, const char *from, const char *to) {
    if (strlen(from) != 2 || strlen(to) != 2) {
        return 0;
    }

    char target[5] = { from[0], from[1], to[0], to[1], '\0' };
    for (int i = 0; i < legal->count; i++) {
        if (strcmp(legal->list[i], target) == 0) {
            return 1;
        }
    }
    return 0;
}

// Apply a move to the chessboard
void apply_move_to_board(chessboard *board, const char *from, const char *to) {
    int from_col = from[0] - 'a';
    int from_row = 8 - (from[1] - '0');
    int to_col   = to[0] - 'a';
    int to_row   = 8 - (to[1] - '0');

    board->squares[to_row][to_col] = board->squares[from_row][from_col];
    board->squares[from_row][from_col] = '.';
}

// Create a new active match 
match *create_match(const char *player1, const char *player2) {
    match *m = malloc(sizeof(match));

    m->match_id = next_match_id++;
    // Randomly assign White and Black
    if (rand() % 2 == 0) {
        strcpy(m->white_user, player1);
        strcpy(m->black_user, player2);
    } else {
        strcpy(m->white_user, player2);
        strcpy(m->black_user, player1);
    }
    m->is_white_turn = 1;
    m->move_count = 0;
    init_chessboard(&m->currentboard);
    get_all_valid_moves(&m->currentboard, m->is_white_turn, &m->valid_moves);
    m->next = match_list;
    match_list = m;
    return m;
}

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

// Prune expired challenges from player's incoming list
void prune_expired_challenges(player *p) {
    time_t now = time(NULL);
    int write_idx = 0;

    for (int i = 0; i < p->incoming_count; i++) {
        if (difftime(now, p->incoming_challenges[i].created_at) < CHALLENGE_TTL_SEC) {
            if (write_idx != i) {
                p->incoming_challenges[write_idx] = p->incoming_challenges[i];
            }
            write_idx++;
        }
    }
    p->incoming_count = write_idx;
}

// Check if target has an active (non-expired) challenge from challenger
int has_challenge_from(player *target, const char *challenger) {
    prune_expired_challenges(target);
    for (int i = 0; i < target->incoming_count; i++) {
        if (strcmp(target->incoming_challenges[i].challenger, challenger) == 0) {
            return 1;
        }
    }
    return 0;
}

// Add a timestamped challenge to target's inbox
int add_challenge(player *target, const char *challenger) {
    prune_expired_challenges(target);
    if (target->incoming_count >= MAX_CHALLENGES) {
        return 0;
    }
    strcpy(target->incoming_challenges[target->incoming_count].challenger, challenger);
    target->incoming_challenges[target->incoming_count].created_at = time(NULL);
    target->incoming_count++;
    return 1;
}

// Remove a single challenger from target's inbox (used on reject / logout / disconnect)
int remove_challenge(player *target, const char *challenger) {
    prune_expired_challenges(target);
    for (int i = 0; i < target->incoming_count; i++) {
        if (strcmp(target->incoming_challenges[i].challenger, challenger) == 0) {
            int remaining = target->incoming_count - i - 1;
            if (remaining > 0) {
                memmove(&target->incoming_challenges[i],
                        &target->incoming_challenges[i + 1],
                        remaining * sizeof(ChallengeInvite));
            }
            target->incoming_count--;
            return 1;
        }
    }
    return 0;
}

// Flush target's inbox and remove any outgoing challenges they sent to others
void clear_player_challenges(const char *username) {
    player *curr = player_list;
    while (curr != NULL) {
        if (strcmp(curr->username, username) == 0) {
            curr->incoming_count = 0;
        } else {
            remove_challenge(curr, username);
        }
        curr = curr->next;
    }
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
        new_player -> incoming_count = 0;
        new_player -> current_matchId = -1;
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
    new_player->incoming_count = 0;
    new_player->current_matchId = -1;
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

int check_input_format(const char *buffer, char *username, char *password) {
    char input_copy[100];
    if (strlen(buffer) >= sizeof(input_copy)) {
        return 0;
    }

    strcpy(input_copy, buffer);
    char *saveptr;
    strtok_r(input_copy, " \t\r\n", &saveptr);
    char *user = strtok_r(NULL, " \t\r\n", &saveptr);
    char *pass = strtok_r(NULL, " \t\r\n", &saveptr);
    char *extra = strtok_r(NULL, " \t\r\n", &saveptr);

    if (user == NULL || pass == NULL || extra != NULL) {
        return 0;
    }
    if (strlen(user) > MAX_USERNAME_LENGTH || strlen(pass) > MAX_PASSWORD_LENGTH) {
        return 0;
    }

    strcpy(username, user);
    strcpy(password, pass);
    return 1;
}

// Handle one connected client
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
            send_message(client_sock, "010 Failure Unknown or invalid command\n");
            continue;
        }

        // REGISTER
        if (strcmp(command, "REGISTER") == 0) {
            char username[MAX_USERNAME_LENGTH + 1];
            char password[MAX_PASSWORD_LENGTH + 1];
            int score = 500;
            if (!check_input_format(buffer, username, password)) {
                write_log("REGISTER", buffer, "-ERR");
                send_message(client_sock, "111 Failure Invalid input format\n");
                continue;
            }

            pthread_mutex_lock(&player_mutex);
            if (find_player(username) != NULL) {
                pthread_mutex_unlock(&player_mutex);
                write_log("REGISTER", username, "-ERR");
                send_message(client_sock, "110 Failure Username already exist\n");
                continue;
            }
            if (!register_player(username, password, score)) {
                pthread_mutex_unlock(&player_mutex);
                write_log("REGISTER", username, "-ERR");
                continue;
            }

            pthread_mutex_unlock(&player_mutex);
            write_log("REGISTER", username, "+OK");
            send_message(client_sock, "100 Success Registration successful\n");
        }

        // LOGIN
        else if (strcmp(command, "LOGIN") == 0) {
            char username[MAX_USERNAME_LENGTH + 1];
            char password[MAX_PASSWORD_LENGTH + 1];
            if (!check_input_format(buffer, username, password)) {
                write_log("LOGIN", buffer, "-ERR");
                send_message(client_sock, "111 Failure Invalid input format\n");
                continue;
            }

            pthread_mutex_lock(&player_mutex);
            player *curr = find_player(username);
            if (curr == NULL) {
                pthread_mutex_unlock(&player_mutex);
                write_log("LOGIN", username, "-ERR");
                send_message(client_sock, "013 Failure Account does not exist\n");
                continue;
            }
            if (strcmp(curr -> password, password) != 0) {
                pthread_mutex_unlock(&player_mutex);
                write_log("LOGIN", username, "-ERR");
                send_message(client_sock, "112 Failure Incorrect password\n");
                continue;
            }
            if (logged_in_player != NULL && curr -> is_logged_in == client_sock) {
                pthread_mutex_unlock(&player_mutex);
                write_log("LOGIN", username, "-ERR");
                send_message(client_sock, "012 Failure Account already logged in\n");
                continue;
            }
            if (curr -> is_logged_in != -1 && curr -> is_logged_in != client_sock) {
                pthread_mutex_unlock(&player_mutex);
                write_log("LOGIN", username, "-ERR");
                send_message(client_sock, "113 Failure Account already logged in on a different session\n");
                continue;
            }

            curr -> is_logged_in = client_sock;
            logged_in_player = curr;
            int rank = get_player_rank(curr);
            int score = curr -> score;
            pthread_mutex_unlock(&player_mutex);

            write_log("LOGIN", username, "+OK");
            snprintf(response, sizeof(response), "101 Success Login successful %d %d\n", score, rank);
            send_message(client_sock, response);
        }

        // LOGOUT
        else if (strcmp(command, "LOGOUT") == 0) {
            pthread_mutex_lock(&player_mutex);
            if (logged_in_player == NULL) {
                pthread_mutex_unlock(&player_mutex);
                write_log("LOGOUT", "", "-ERR");
                send_message(client_sock, "011 Failure Client not logged in\n");
                continue;
            }

            char logged_out_user[MAX_USERNAME_LENGTH + 1];
            strcpy(logged_out_user, logged_in_player->username);

            clear_player_challenges(logged_out_user);
            logged_in_player -> is_logged_in = -1;
            logged_in_player -> is_in_match = 0;
            logged_in_player -> current_matchId = -1;
            pthread_mutex_unlock(&player_mutex);

            write_log("LOGOUT", logged_out_user, "+OK");
            send_message(client_sock, "102 Success Logout successful\n");
        }

        // GET_PLAYERS
        else if (strcmp(command, "GET_PLAYERS") == 0) {
            pthread_mutex_lock(&player_mutex);
            if (logged_in_player == NULL) {
                pthread_mutex_unlock(&player_mutex);
                write_log("GET_PLAYERS", "", "-ERR");
                send_message(client_sock, "011 Failure Client not logged in\n");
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
            snprintf(response, sizeof(response), "200 Success %s\n", payload);
            send_message(client_sock, response);
        }

        // CHALLENGE
        else if (strcmp(command, "CHALLENGE") == 0){
            char target_name[MAX_USERNAME_LENGTH + 1];
            int count = sscanf(buffer, "%19s %30s", command, target_name);
            if (count != 2) {
                write_log("CHALLENGE", buffer, "-ERR");
                send_message(client_sock, "010 Failure Unknown or invalid command\n");
                continue;
            }

            pthread_mutex_lock(&player_mutex);
            if (logged_in_player == NULL) {
                pthread_mutex_unlock(&player_mutex);
                write_log("CHALLENGE", target_name, "-ERR");
                send_message(client_sock, "011 Failure Client not logged in\n");
                continue;
            }

            if (logged_in_player->is_in_match) {
                pthread_mutex_unlock(&player_mutex);
                write_log("CHALLENGE", target_name, "-ERR");
                send_message(client_sock, "014 Failure Account already in a match\n");
                continue;
            }

            if (strcmp(logged_in_player->username, target_name) == 0) {
                pthread_mutex_unlock(&player_mutex);
                write_log("CHALLENGE", target_name, "-ERR");
                send_message(client_sock, "211 Failure Client challenged themselves\n");
                continue;
            }

            player *target = find_player(target_name);
            if (target == NULL) {
                pthread_mutex_unlock(&player_mutex);
                write_log("CHALLENGE", target_name, "-ERR");
                send_message(client_sock, "013 Failure Account does not exist\n");
                continue;
            }

            if (target->is_logged_in == -1) {
                pthread_mutex_unlock(&player_mutex);
                write_log("CHALLENGE", target_name, "-ERR");
                send_message(client_sock, "016 Failure Target not logged in\n");
                continue;
            }

            if (target->is_in_match) {
                pthread_mutex_unlock(&player_mutex);
                write_log("CHALLENGE", target_name, "-ERR");
                send_message(client_sock, "014 Failure Account already in a match\n");
                continue;
            }

            // Target must be within +/- 10 rank boundary 
            int my_rank = get_player_rank(logged_in_player);
            int target_rank = get_player_rank(target);
            if (abs(my_rank - target_rank) > 10) {
                pthread_mutex_unlock(&player_mutex);
                write_log("CHALLENGE", target_name, "-ERR");
                send_message(client_sock, "213 Failure Target not in rank range boundary\n");
                continue;
            }

            if (has_challenge_from(target, logged_in_player->username)) {
                pthread_mutex_unlock(&player_mutex);
                write_log("CHALLENGE", target_name, "-ERR");
                send_message(client_sock, "212 Failure Client already has a pending challenge to target\n");
                continue;
            }

            // Store challenge in target's incoming list
            add_challenge(target, logged_in_player->username);
            int target_sock = target->is_logged_in;
            char challenger_name[MAX_USERNAME_LENGTH + 1];
            strcpy(challenger_name, logged_in_player->username);

            pthread_mutex_unlock(&player_mutex);

            write_log("CHALLENGE", target_name, "+OK");
            send_message(client_sock, "201 Success Challenge sent successful\n");

            char push_msg[BUFFER_SIZE];
            snprintf(push_msg, sizeof(push_msg), "221 Server Push %s\n", challenger_name);
            send_message(target_sock, push_msg);
        }

        // GET_CHALLENGES
        else if (strcmp(command, "GET_CHALLENGES") == 0) {
            pthread_mutex_lock(&player_mutex);
            if (logged_in_player == NULL) {
                pthread_mutex_unlock(&player_mutex);
                write_log("GET_CHALLENGES", "", "-ERR");
                send_message(client_sock, "011 Failure Client not logged in\n");
                continue;
            }

            prune_expired_challenges(logged_in_player);

            char requester[MAX_USERNAME_LENGTH + 1];
            strcpy(requester, logged_in_player->username);

            char payload[BUFFER_SIZE];
            payload[0] = '\0';
            int first = 1;

            for (int i = 0; i < logged_in_player->incoming_count; i++) {
                const char *challenger_name = logged_in_player->incoming_challenges[i].challenger;
                char entry[MAX_USERNAME_LENGTH + 4];
                snprintf(entry, sizeof(entry), "%s%s", first ? "" : ";", challenger_name);

                if (strlen(payload) + strlen(entry) < sizeof(payload) - 1) {
                    strcat(payload, entry);
                    first = 0;
                }
            }

            pthread_mutex_unlock(&player_mutex);

            write_log("GET_CHALLENGES", requester, "+OK");
            snprintf(response, sizeof(response), "204 Success %s\n", payload);
            send_message(client_sock, response);
        }

        // CHALLENGE_REJECT
        else if (strcmp(command, "CHALLENGE_REJECT") == 0) {
            char challenger_name[MAX_USERNAME_LENGTH + 1];
            int count = sscanf(buffer, "%19s %30s", command, challenger_name);
            if (count != 2) {
                write_log("CHALLENGE_REJECT", buffer, "-ERR");
                send_message(client_sock, "010 Failure Unknown or invalid command\n");
                continue;
            }

            pthread_mutex_lock(&player_mutex);

            // Client must be logged in
            if (logged_in_player == NULL) {
                pthread_mutex_unlock(&player_mutex);
                write_log("CHALLENGE_REJECT", challenger_name, "-ERR");
                send_message(client_sock, "011 Failure Client not logged in\n");
                continue;
            }

            player *challenger = find_player(challenger_name);
            if (challenger == NULL) {
                pthread_mutex_unlock(&player_mutex);
                write_log("CHALLENGE_REJECT", challenger_name, "-ERR");
                send_message(client_sock, "013 Failure Account does not exist\n");
                continue;
            }

            // Remove active (non-expired) invitation; fail with 213 if missing or expired
            if (!remove_challenge(logged_in_player, challenger_name)) {
                pthread_mutex_unlock(&player_mutex);
                write_log("CHALLENGE_REJECT", challenger_name, "-ERR");
                send_message(client_sock, "213 Failure Challenge expired or invalid\n");
                continue;
            }

            // Copy client name and challenger socket (if still online) before unlocking
            char client_name[MAX_USERNAME_LENGTH + 1];
            strcpy(client_name, logged_in_player->username);
            int challenger_sock = challenger->is_logged_in;

            pthread_mutex_unlock(&player_mutex);

            // Confirm to rejecting client (203)
            write_log("CHALLENGE_REJECT", challenger_name, "+OK");
            send_message(client_sock, "203 Success Challenge reject successful\n");

            // Push rejection notice to original challenger if still connected (223)
            if (challenger_sock != -1) {
                char push_msg[BUFFER_SIZE];
                snprintf(push_msg, sizeof(push_msg), "223 Server Push %s\n", client_name);
                send_message(challenger_sock, push_msg);
            }
        }

        // CHALLENGE_ACCEPT <challenger>
        else if (strcmp(command, "CHALLENGE_ACCEPT") == 0) {
            char challenger_name[MAX_USERNAME_LENGTH + 1];
            int count = sscanf(buffer, "%19s %30s", command, challenger_name);
            if (count != 2) {
                write_log("CHALLENGE_ACCEPT", buffer, "-ERR");
                send_message(client_sock, "010 Failure Unknown or invalid command\n");
                continue;
            }

            pthread_mutex_lock(&player_mutex);

            // Client must be logged in
            if (logged_in_player == NULL) {
                pthread_mutex_unlock(&player_mutex);
                write_log("CHALLENGE_ACCEPT", challenger_name, "-ERR");
                send_message(client_sock, "011 Failure Client not logged in\n");
                continue;
            }

            // Client must not already be in a match
            if (logged_in_player->is_in_match) {
                pthread_mutex_unlock(&player_mutex);
                write_log("CHALLENGE_ACCEPT", challenger_name, "-ERR");
                send_message(client_sock, "014 Failure Account already in a match\n");
                continue;
            }

            // Challenger account must exist
            player *challenger = find_player(challenger_name);
            if (challenger == NULL) {
                pthread_mutex_unlock(&player_mutex);
                write_log("CHALLENGE_ACCEPT", challenger_name, "-ERR");
                send_message(client_sock, "013 Failure Account does not exist\n");
                continue;
            }

            // Challenger must still be logged in
            if (challenger->is_logged_in == -1) {
                pthread_mutex_unlock(&player_mutex);
                write_log("CHALLENGE_ACCEPT", challenger_name, "-ERR");
                send_message(client_sock, "016 Failure Target not logged in\n");
                continue;
            }

            // Invitation must exist and not be expired
            if (!has_challenge_from(logged_in_player, challenger_name)) {
                pthread_mutex_unlock(&player_mutex);
                write_log("CHALLENGE_ACCEPT", challenger_name, "-ERR");
                send_message(client_sock, "213 Failure Challenge expired or invalid\n");
                continue;
            }

            // Challenger must not in another match
            if (challenger->is_in_match) {
                remove_challenge(logged_in_player, challenger_name);
                pthread_mutex_unlock(&player_mutex);
                write_log("CHALLENGE_ACCEPT", challenger_name, "-ERR");
                send_message(client_sock, "014 Failure Account already in a match\n");
                continue;
            }

            // Create match, mark both players in-match, and flush their challenge lists
            match *new_match = create_match(challenger->username, logged_in_player->username);

            logged_in_player->is_in_match = 1;
            challenger->is_in_match = 1;
            logged_in_player->current_matchId = new_match->match_id;
            challenger->current_matchId = new_match->match_id;
            clear_player_challenges(logged_in_player->username);
            clear_player_challenges(challenger->username);

            int challenger_sock = challenger->is_logged_in;
            char target_name[MAX_USERNAME_LENGTH + 1];
            char white_user[MAX_USERNAME_LENGTH + 1];
            char black_user[MAX_USERNAME_LENGTH + 1];
            strcpy(target_name, logged_in_player->username);
            strcpy(white_user, new_match->white_user);
            strcpy(black_user, new_match->black_user);

            pthread_mutex_unlock(&player_mutex);

            write_log("CHALLENGE_ACCEPT", challenger_name, "+OK");

            // Confirm acceptance to target (202)
            snprintf(response, sizeof(response), "202 Success Challenge accepted %s\n", challenger_name);
            send_message(client_sock, response);

            // Notify challenger that target accepted (222)
            char push_accept[BUFFER_SIZE];
            snprintf(push_accept, sizeof(push_accept), "222 Server Push %s\n", target_name);
            send_message(challenger_sock, push_accept);

            // Notify both players that the match has started with assigned colors (320)
            char push_start[BUFFER_SIZE];
            snprintf(push_start, sizeof(push_start), "320 Server Push %s %s\n", white_user, black_user);
            send_message(client_sock, push_start);
            send_message(challenger_sock, push_start);
        }

        // MOVE
        else if (strcmp(command, "MOVE") == 0) {
            char from[8], to[8];
            int count = sscanf(buffer, "%19s %7s %7s", command, from, to);
            if (count != 3) {
                write_log("MOVE", buffer, "-ERR");
                send_message(client_sock, "010 Failure Unknown or invalid command\n");
                continue;
            }

            pthread_mutex_lock(&player_mutex);

            if (logged_in_player == NULL) {
                pthread_mutex_unlock(&player_mutex);
                write_log("MOVE", buffer, "-ERR");
                send_message(client_sock, "011 Failure Client not logged in\n");
                continue;
            }

            // Client must be in a match
            if (!logged_in_player->is_in_match) {
                pthread_mutex_unlock(&player_mutex);
                write_log("MOVE", logged_in_player->username, "-ERR");
                send_message(client_sock, "015 Failure Match does not exist\n");
                continue;
            }

            match *m = find_match_by_id(logged_in_player->current_matchId);
            if (m == NULL) {
                pthread_mutex_unlock(&player_mutex);
                write_log("MOVE", logged_in_player->username, "-ERR");
                send_message(client_sock, "015 Failure Match does not exist\n");
                continue;
            }

            // Check player's turn
            int is_white_player = (strcmp(logged_in_player->username, m->white_user) == 0);
            if (is_white_player != m->is_white_turn) {
                pthread_mutex_unlock(&player_mutex);
                write_log("MOVE", logged_in_player->username, "-ERR");
                send_message(client_sock, "311 Failure Not player's turn to move\n");
                continue;
            }

            // Validate against the cached MoveList
            if (!is_move_in_list(&m->valid_moves, from, to)) {
                pthread_mutex_unlock(&player_mutex);
                write_log("MOVE", logged_in_player->username, "-ERR");
                send_message(client_sock, "310 Failure Invalid chess move\n");
                continue;
            }

            // Apply move to currentboard & record it in m->moves[]
            apply_move_to_board(&m->currentboard, from, to);
            record_move(m, from, to);

            // Flip turn and refresh cached valid moves for the next player
            m->is_white_turn = !m->is_white_turn;
            get_all_valid_moves(&m->currentboard, m->is_white_turn, &m->valid_moves);

            const char *opponent_name = is_white_player ? m->black_user : m->white_user;
            player *opponent = find_player(opponent_name);
            int opponent_sock = (opponent != NULL) ? opponent->is_logged_in : -1;

            char mover_name[MAX_USERNAME_LENGTH + 1];
            strcpy(mover_name, logged_in_player->username);

            pthread_mutex_unlock(&player_mutex);

            // Reply to mover and push to opponent
            write_log("MOVE", mover_name, "+OK");
            send_message(client_sock, "300 Success Move accepted\n");

            if (opponent_sock != -1) {
                char push_msg[BUFFER_SIZE];
                snprintf(push_msg, sizeof(push_msg), "321 Server Push %s %s\n", from, to);
                send_message(opponent_sock, push_msg);
            }
        }
        else {
            write_log("UNKNOWN", command, "-ERR");
            send_message(client_sock, "010 Failure Unknown or invalid command\n");
        }
    }

    // Client disconnected abruptly
    pthread_mutex_lock(&player_mutex);
    if (logged_in_player != NULL) {
        write_log("DISCONNECT", logged_in_player->username, "+OK");
        clear_player_challenges(logged_in_player->username);
        logged_in_player -> is_logged_in = -1;
        logged_in_player -> is_in_match = 0;
        logged_in_player -> current_matchId = -1;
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
    srand((unsigned int)time(NULL)); // Seed the random number generator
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
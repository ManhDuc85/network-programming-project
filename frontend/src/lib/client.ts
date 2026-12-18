import path from 'path';
import koffi from 'koffi';

// Load compiled C shared library
const libPath = path.resolve(process.cwd(), '../backend/client.so');
const lib = koffi.load(libPath);

// Bind exact C function signatures
export const cConnectToServer = lib.func('int connect_to_server(const char *server_ip, int server_port)');
export const cSendCommand = lib.func('intptr_t send_command(int sock, const char *message, uint8_t *out_buf, size_t max_len)');
export const cPopPushMessage = lib.func('intptr_t pop_push_message(int sock, uint8_t *out_buf, size_t max_len)');
export const cCloseConnection = lib.func('void close_connection(int sock)');

// Store active socket fds per player session ID
const globalForSockets = globalThis as unknown as {
  activeSockets?: Map<string, number>;
};
export const activeSockets = globalForSockets.activeSockets ?? new Map<string, number>();
globalForSockets.activeSockets = activeSockets;
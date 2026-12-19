import path from 'path';
import koffi from 'koffi';

const libPath = path.resolve(process.cwd(), '../backend/client.so');
const lib = koffi.load(libPath);

export const cConnectToServer = lib.func(
  'int connect_to_server(const char *server_ip, int server_port)'
);

export const cSendMessage = lib.func(
  'int send_message(int sock, const char *message)'
);

export const cStartReceiver = lib.func(
  'int start_receiver(int sock)'
);

export const cGetResponse = lib.func(
  'int get_response(int sock, char *buffer, size_t max_len)'
);

export const cGetServerPush = lib.func(
  'int get_server_push(int sock, char *buffer, size_t max_len)'
);

export const cCloseConnection = lib.func(
  'void close_connection(int sock)'
);

const globalForSockets = globalThis as unknown as {
  activeSockets?: Map<string, number>;
};

export const activeSockets =
  globalForSockets.activeSockets ?? new Map<string, number>();

globalForSockets.activeSockets = activeSockets;

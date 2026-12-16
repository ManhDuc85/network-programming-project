'use server';

import {
  cConnectToServer,
  cSendMessage,
  cReadLine,
  cCloseConnection,
  activeSockets,
} from '@/lib/client';

const SERVER_IP = process.env.CHESS_SERVER_IP || '127.0.0.1';
const SERVER_PORT = Number(process.env.CHESS_SERVER_PORT || 5500);

export async function sendTcpCommand(
  sessionId: string,
  command: string,
  args: Record<string, string> = {}
) {
  let sock = activeSockets.get(sessionId);

  if (sock === undefined || sock < 0) {
    sock = cConnectToServer(SERVER_IP, SERVER_PORT);
    if (sock < 0) {
      return { ok: false, error: `Cannot connect to ${SERVER_IP}:${SERVER_PORT} (code ${sock})` };
    }
    activeSockets.set(sessionId, sock);
  }

  let wireMessage = '';
  if (command === 'LOGIN') {
    wireMessage = `LOGIN ${args.username} ${args.password}\r\n`;
  } else if (command === 'REGISTER') {
    wireMessage = `REGISTER ${args.username} ${args.password}\r\n`;
  } else if (command === 'LOGOUT') {
    wireMessage = `LOGOUT\r\n`;
  } else if (command === 'GET_PLAYERS') {
    wireMessage = `GET_PLAYERS\r\n`;
  } else if (command === 'GET_CHALLENGES') {
    wireMessage = `GET_CHALLENGES\r\n`;
  } else if (command === 'CHALLENGE' || command === 'SEND_CHALLENGE') {
    wireMessage = `CHALLENGE ${args.target}\r\n`;
  } else if (command === 'CHALLENGE_ACCEPT' || command === 'ACCEPT_CHALLENGE') {
    wireMessage = `CHALLENGE_ACCEPT ${args.challenger || args.from}\r\n`;
  } else if (command === 'CHALLENGE_REJECT' || command === 'REJECT_CHALLENGE') {
    wireMessage = `CHALLENGE_REJECT ${args.challenger || args.from}\r\n`;
  } else {
    return { ok: false, error: `Command ${command} not yet implemented on server.` };
  }

  if (cSendMessage(sock, wireMessage) < 0) {
    cCloseConnection(sock);
    activeSockets.delete(sessionId);
    return { ok: false, error: 'Connection lost while sending.' };
  }

  const buf = Buffer.alloc(5001);
  const bytesRead = Number(cReadLine(sock, buf, buf.length));
  if (bytesRead <= 0) {
    cCloseConnection(sock);
    activeSockets.delete(sessionId);
    return { ok: false, error: 'Server closed the connection.' };
  }

  const rawResponse = buf.subarray(0, bytesRead).toString('utf8');
  const code = rawResponse.slice(0, 3);

  // Success response codes
  const successCodes = ['100', '101', '102', '200', '201', '202', '203', '204', '300', '301'];

  return {
    ok: successCodes.includes(code),
    code,
    rawResponse,
  };
}
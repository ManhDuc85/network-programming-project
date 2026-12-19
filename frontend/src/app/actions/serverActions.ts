'use server';

import {
  cConnectToServer,
  cSendCommand,
  cPopPushMessage,
  cCloseConnection,
  activeSockets,
} from '@/lib/client';
import { PUSH_CODE, SUCCESS_CODE } from '@shared/types/protocols';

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
    wireMessage = `LOGIN ${args.username} ${args.password}\n`;
  } 
  else if (command === 'REGISTER') {
    wireMessage = `REGISTER ${args.username} ${args.password}\n`;
  } 
  else if (command === 'LOGOUT') {
    wireMessage = `LOGOUT\n`;
  } 
  else if (command === 'GET_PLAYERS') {
    wireMessage = `GET_PLAYERS\n`;
  } 
  else if (command === 'GET_CHALLENGES') {
    wireMessage = `GET_CHALLENGES\n`;
  } 
  else if (command === 'CHALLENGE' || command === 'SEND_CHALLENGE') {
    wireMessage = `CHALLENGE ${args.target}\n`;
  } 
  else if (command === 'CHALLENGE_ACCEPT' || command === 'ACCEPT_CHALLENGE') {
    wireMessage = `CHALLENGE_ACCEPT ${args.challenger || args.from}\n`;
  } 
  else if (command === 'CHALLENGE_REJECT' || command === 'REJECT_CHALLENGE') {
    wireMessage = `CHALLENGE_REJECT ${args.challenger || args.from}\n`;
  } 
  else if (command === 'MOVE') {
    wireMessage = `MOVE ${args.from} ${args.to}\n`;
  } 
  else if (command === 'RESIGN') {
    wireMessage = `RESIGN\n`;
  }
  else {
    return { ok: false, error: `Command ${command} not yet implemented on server.` };
  }

  const buf = Buffer.alloc(5001);
  const bytesRead = Number(cSendCommand(sock, wireMessage, buf, buf.length));
  if (bytesRead <= 0) {
    cCloseConnection(sock);
    activeSockets.delete(sessionId);
    return { ok: false, error: 'Server closed the connection.' };
  }

  const rawResponse = buf.subarray(0, bytesRead).toString('utf8');
  const code = rawResponse.slice(0, 3);

  return {
    ok: Object.values(SUCCESS_CODE).some((successCode) => successCode === code),
    code,
    rawResponse,
  };
}

export async function pollPushMessage(sessionId: string) {
  const sock = activeSockets.get(sessionId);
  if (sock === undefined || sock < 0) {
    return { ok: false, hasPush: false, disconnected: true };
  }

  const buf = Buffer.alloc(5001);
  const bytesRead = Number(cPopPushMessage(sock, buf, buf.length));

  if (bytesRead < 0) {
    cCloseConnection(sock);
    activeSockets.delete(sessionId);
    return { ok: false, hasPush: false, disconnected: true };
  }
  if (bytesRead === 0) {
    return { ok: true, hasPush: false };
  }

  const rawResponse = buf.subarray(0, bytesRead).toString('utf8');
  const code = rawResponse.slice(0, 3);
  return { ok: true, hasPush: true, code, rawResponse };
}
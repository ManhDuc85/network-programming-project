'use client';

import React, { createContext, useContext, useEffect, useRef, useState } from 'react';
import { useRouter } from 'next/navigation';
import type { Invitation, MatchState } from '@/types/chess';

interface SocketContextValue {
  username: string | null;
  opponents: string[] | null;
  invitations: Invitation[] | null;
  activeMatch: MatchState | null;
  statusBanner: { text: string; type: 'success' | 'error' } | null;
  send: (type: string, payload?: Record<string, unknown>) => void;
  logout: () => void;
}

const SocketContext = createContext<SocketContextValue | null>(null);

const WS_URL = 'ws://localhost:8080';
const MOCK_MODE = true;

export function SocketProvider({ children }: { children: React.ReactNode }) {
  const router = useRouter();
  const wsRef = useRef<WebSocket | null>(null);

  const [username, setUsername] = useState<string | null>(null);
  const [opponents, setOpponents] = useState<string[] | null>(null);
  const [invitations, setInvitations] = useState<Invitation[] | null>(null);
  const [activeMatch, setActiveMatch] = useState<MatchState | null>(null);
  const [statusBanner, setStatusBanner] = useState<{ text: string; type: 'success' | 'error' } | null>(null);

  useEffect(() => {
    if (MOCK_MODE) return;

    const ws = new WebSocket(WS_URL);
    wsRef.current = ws;

    ws.onmessage = (event) => {
      const msg = JSON.parse(event.data);
      handleServerMessage(msg);
    };

    return () => ws.close();
  }, []);

  const handleServerMessage = (msg: any) => {
    switch (msg.type) {
      case 'LOGIN_RES':
        if (msg.code === 110) {
          setUsername(msg.username);
          setStatusBanner(null);
          router.push('/');
        } else {
          setStatusBanner({ text: msg.message || 'Login failed', type: 'error' });
        }
        break;

      case 'REGISTER_RES':
        if (msg.code === 111) {
          setStatusBanner({ text: 'Account created! Please log in.', type: 'success' });
          router.push('/login');
        } else {
          setStatusBanner({ text: msg.message || 'Registration failed', type: 'error' });
        }
        break;

      case 'OPPONENTS_LIST':
        setOpponents(msg.opponents || []);
        break;

      case 'INVITATIONS_LIST':
        setInvitations(msg.invitations || []);
        break;

      case 'CHALLENGE_SENT':
        setStatusBanner({ text: `Challenge sent to ${msg.target}. Waiting...`, type: 'success' });
        break;

      case 'MATCH_START':
        setActiveMatch(msg);
        setStatusBanner(null);
        router.push(`/match/${msg.matchId}`);
        break;

      case 'GAME_STATE':
        setActiveMatch((prev) => (prev ? { ...prev, ...msg } : msg));
        break;
    }
  };

  const send = (type: string, payload: Record<string, unknown> = {}) => {
    if (MOCK_MODE) {
      simulateMockResponse(type, payload);
      return;
    }
    if (wsRef.current?.readyState === WebSocket.OPEN) {
      wsRef.current.send(JSON.stringify({ type, ...payload }));
    }
  };

  const simulateMockResponse = (type: string, payload: Record<string, unknown>) => {
    setTimeout(() => {
      if (type === 'LOGIN') {
        handleServerMessage({ type: 'LOGIN_RES', code: 110, username: payload.username });
      } else if (type === 'REGISTER') {
        handleServerMessage({ type: 'REGISTER_RES', code: 111, username: payload.username });
      } else if (type === 'GET_OPPONENTS') {
        handleServerMessage({ type: 'OPPONENTS_LIST', opponents: ['Minh_HUST', 'Khang_SOICT', 'Player_03'] });
      } else if (type === 'GET_INVITATIONS') {
        handleServerMessage({
          type: 'INVITATIONS_LIST',
          invitations: [
            { inviteId: 'inv_101', from: 'Khang_SOICT' },
            { inviteId: 'inv_102', from: 'Grandmaster_VN' },
          ],
        });
      } else if (type === 'SEND_CHALLENGE') {
        handleServerMessage({ type: 'CHALLENGE_SENT', target: payload.target });
        setTimeout(() => {
          handleServerMessage({
            type: 'MATCH_START',
            matchId: 'match_999',
            color: 'white',
            opponent: payload.target,
            fen: 'rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1',
            turnColor: 'white',
            dests: { e2: ['e3', 'e4'], d2: ['d3', 'd4'], g1: ['f3', 'h3'], b1: ['a3', 'c3'] },
          });
        }, 1500);
      } else if (type === 'ACCEPT_CHALLENGE') {
        handleServerMessage({
          type: 'MATCH_START',
          matchId: 'match_888',
          color: 'black',
          opponent: payload.from,
          fen: 'rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1',
          turnColor: 'white',
          dests: {},
        });
      }
    }, 150);
  };

  const logout = () => {
    setUsername(null);
    setOpponents(null);
    setInvitations(null);
    setActiveMatch(null);
    router.push('/login');
  };

  return (
    <SocketContext.Provider
      value={{ username, opponents, invitations, activeMatch, statusBanner, send, logout }}
    >
      {children}
    </SocketContext.Provider>
  );
}

export const useSocket = () => {
  const ctx = useContext(SocketContext);
  if (!ctx) throw new Error('useSocket must be used inside SocketProvider');
  return ctx;
};
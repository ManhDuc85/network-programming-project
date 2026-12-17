'use client';

import { useEffect, useState } from 'react';
import { useRouter } from 'next/navigation';
import { sendTcpCommand } from '@/app/actions/serverActions';
import { ActiveMatch, Challenge, CHESS_SIDE, MatchResult, Opponent } from '@shared/types/constants';
import { PUSH_CODE, SUCCESS_CODE } from '@shared/types/protocols'
import styles from './page.module.scss';
import OpponentList from '@/components/lobby/opponent-list/page';
import InvitationList from '@/components/lobby/invitations-list/page';
import ChessBoard from '@/components/games/chess-board/page';

function getSessionId(): string {
  let sessionId = localStorage.getItem('tabSessionId');
  if (!sessionId) {
    sessionId = crypto.randomUUID();
    localStorage.setItem('tabSessionId', sessionId);
  }
  return sessionId;
}

export default function HomePage() {
  const router = useRouter();
  const [username, setUsername] = useState<string | null>(null);
  const [checkedAuth, setCheckedAuth] = useState(false);
  const [opponents, setOpponents] = useState<Opponent[] | null>(null);
  const [challenges, setChallenges] = useState<Challenge[] | null>(null);
  const [activeMatch, setActiveMatch] = useState<ActiveMatch | null>(null);
  const [opponentMove, setOpponentMove] = useState<{
  from: string;
  to: string;
  } | null>(null);
  const [myMove, setMyMove] = useState<{
    from: string;
    to: string;
  } | null>(null);
  const [myMoveValidated, setMyMoveValidated] = useState<{
    from: string;
    to: string;
  } | null>(null);
  const [matchResult, setMatchResult] = useState<MatchResult | null>(null);
  const [statusBanner, setStatusBanner] = useState<{
    text: string;
    type: 'success' | 'error';
  } | null>(null);

  useEffect(() => {
    const savedUser = localStorage.getItem('username');
    if (!savedUser) {
      router.replace('/login');
    } else {
      setUsername(savedUser);
    }
    setCheckedAuth(true);
  }, [router]);

  const handleCommand = async (command: string, args: Record<string, string> = {}) => {
    setStatusBanner(null);
    if(command === 'MOVE') {
      setMyMove({ from: args['from'], to: args['to'] });
    }
    const res = await sendTcpCommand(getSessionId(), command, args);

    if (!res.ok) {
      setStatusBanner({
        text: `${res.rawResponse}.`,
        type: 'error',
      });
      return;
    }
    else {
      setStatusBanner({
        text: `${res.code} command succeeded.`,
        type: 'success',
      });
    }

    if (res.code === SUCCESS_CODE.GET_PLAYERS) {
      // Strip any invisible null bytes (\0) returned by the C buffer
      const raw = (res.rawResponse || '').replace(/\0/g, '');
      const payload = raw.replace(/^200\s+Success\s*/, '').trim();

      if (!payload) {
        setOpponents([]);
      } 
      else {
        // Use parseInt() instead of Number() so trailing characters never produce NaN
        const parsedList: Opponent[] = payload
          .split(';')
          .map((entry) => {
            const [u, r, s] = entry.split(',').map((item) => item.trim());
            return {
              username: u,
              rank: parseInt(r, 10) || 0,
              score: parseInt(s, 10) || 0,
            };
          })
          .filter((p) => Boolean(p.username));

        setOpponents(parsedList);
      }
    }
    else if (res.code === SUCCESS_CODE.GET_CHALLENGES) {
      const raw = (res.rawResponse || '').replace(/\0/g, '');
      const payload = raw.replace(/^204\s+Success\s*/, '').trim();

      if (!payload) {
        setChallenges([]);
      } 
      else {
        const parsedList: Challenge[] = payload
          .split(';')
          .map((username) => username.trim())
          .filter(Boolean)
          .map((username) => ({ username }));

        setChallenges(parsedList);
      }
    }
    else if (res.code === SUCCESS_CODE.CHALLENGE_ACCEPT) {
      const raw = (res.rawResponse || '').replace(/\0/g, '').trim();
      const target = raw.split(/\s+/)[4];

      setChallenges([]);
      setStatusBanner({
        text: `Challenge accepted${target ? ` (Opponent: ${target})` : ''}. Starting match...`,
        type: 'success',
      });
    }
    else if (res.code === SUCCESS_CODE.MOVE) {
      setMyMoveValidated({ from: myMove.from, to: myMove.to });
      return res.ok;
    }
    else if (res.code === PUSH_CODE.CHALLENGE_ACCEPTED) {
      const raw = (res.rawResponse || '').replace(/\0/g, '').trim();
      const target = raw.split(/\s+/)[3];

      setChallenges([]);
      setStatusBanner({
        text: `${target || 'Opponent'} accepted your challenge!`,
        type: 'success',
      });
    }
    else if (res.code === PUSH_CODE.MATCH_START) {
      const raw = (res.rawResponse || '').replace(/\0/g, '').trim();
      const [, , , whiteUser, blackUser] = raw.split(/\s+/);

      setActiveMatch({
        whiteUser,
        blackUser,
        myColor: username === whiteUser ? CHESS_SIDE.WHITE : CHESS_SIDE.BLACK,
      });
      setOpponentMove(null);
      setMyMove(null);
      setMatchResult(null);
      setChallenges(null);
      setOpponents(null);
      setStatusBanner({
        text: `Match started against ${username === whiteUser ? blackUser : whiteUser}.`,
        type: 'success',
      });
    }
    else if (res.code === PUSH_CODE.OPPONENT_MOVE) {
      const raw = (res.rawResponse || '').replace(/\0/g, '').trim();
      const [, , , from, to] = raw.split(/\s+/);

      setOpponentMove({ from, to });
      setStatusBanner({
        text: `Opponent moved from ${from} to ${to}.`,
        type: 'success',
      });
    }
  };

  const handleLogout = async () => {
    await sendTcpCommand(getSessionId(), 'LOGOUT');
    localStorage.removeItem('username');
    localStorage.removeItem('score');
    localStorage.removeItem('rank');
    localStorage.removeItem('tabSessionId');
    router.replace('/login');
  };

  if (!checkedAuth || !username) return null;

  return (
    <main className={styles.container}>
      <header className={styles.header}>
        <h1 className={styles.title}>Welcome, {username}</h1>
        <button onClick={handleLogout} className={styles.logoutBtn}>
          Logout
        </button>
      </header>

      {statusBanner && (
        <p
          className={`${styles.statusBanner} ${
            statusBanner.type === 'error' ? styles.error : styles.success
          }`}
        >
          {statusBanner.text}
        </p>
      )}

      <div className={styles.actions}>
        <button
          onClick={() => handleCommand('GET_PLAYERS')}
          className={styles.primaryBtn}
        >
          Get Opponent List
        </button>
        <button
          onClick={() => handleCommand('GET_CHALLENGES')}
          className={styles.primaryBtn}
        >
          Get All Challenge Invitations
        </button>
      </div>

      <div className={styles.panelsGrid}>
        {opponents !== null && (
          <OpponentList
            opponents={opponents}
            currentUser={username}
            onClose={() => setOpponents(null)}
            onChallenge={(target) => handleCommand('CHALLENGE', { target })}
          />
        )}

        {challenges !== null && (
          <InvitationList
            challenges={challenges}
            onClose={() => setChallenges(null)}
            onAccept={(challenger) =>
              handleCommand('CHALLENGE_ACCEPT', { challenger })
            }
            onReject={(challenger) =>
              handleCommand('CHALLENGE_REJECT', { challenger })
            }
          />
        )}
      </div>

      {activeMatch && (
        <ChessBoard
          match={activeMatch}
          currentUser={username}
          opponentMove={opponentMove}
          myMove={myMoveValidated}
          matchResult={matchResult}
          onSendMove={async (from, to) => {
             await handleCommand('MOVE', { from, to });
          }}
          onResign={async () => {
            await handleCommand('RESIGN');
          }}
          onExitMatch={() => {
            setActiveMatch(null);
            setMatchResult(null);
            setOpponentMove(null);
            setMyMove(null);
            setMyMoveValidated(null);
          }}
        />
      )}
    </main>
  );
}
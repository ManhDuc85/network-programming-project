'use client';

import { useEffect, useState } from 'react';
import { useRouter } from 'next/navigation';
import { getTcpServerPush, sendTcpCommand } from '@/app/actions/serverActions';
import {
  ActiveMatch,
  Challenge,
  CHESS_SIDE,
  MatchResult,
  Opponent,
} from '@shared/types/constants';
import { ERROR_CODE, PUSH_CODE, SUCCESS_CODE } from '@shared/types/protocols';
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
  const [boardLocked, setBoardLocked] = useState(false);
  const [opponentMove, setOpponentMove] = useState<{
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
  const [pushBanner, setPushBanner] = useState<string | null>(null);

  useEffect(() => {
    const savedUser = localStorage.getItem('username');
    if (!savedUser) {
      router.replace('/login');
    } else {
      setUsername(savedUser);
    }
    setCheckedAuth(true);
  }, [router]);

  const downloadMatchLog = (filename: string) => {
    const a = document.createElement('a');
    a.href = `/api/match-log/${encodeURIComponent(filename)}`;
    a.download = filename;
    document.body.appendChild(a);
    a.click();
    a.remove();
  };

  const handleCommand = async (
    command: string,
    args: Record<string, string> = {}
  ) => {
    setStatusBanner(null);
    const res = await sendTcpCommand(getSessionId(), command, args);

    if (!res.ok) {
      if (res.code === ERROR_CODE.INVALID_MOVE) {
        setMyMoveValidated(null);
        setBoardLocked(false);
        setStatusBanner({
          text: 'Invalid move.',
          type: 'error',
        });
      } else {
        setStatusBanner({
          text: `${res.rawResponse || res.error || 'Command failed.'}`,
          type: 'error',
        });
      }
    }
    else {
      if (res.code === SUCCESS_CODE.GET_PLAYERS) {
        // Strip invisible null bytes (\0) returned by the C buffer
        const raw = (res.rawResponse || '').replace(/\0/g, '');
        const payload = raw.replace(/^200\s+Success\s*/, '').trim();

        if (!payload) {
          setOpponents([]);
        } else {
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

        setStatusBanner({
          text: `${res.code} command succeeded.`,
          type: 'success',
        });  

      } else if (res.code === SUCCESS_CODE.GET_CHALLENGES) {
        const raw = (res.rawResponse || '').replace(/\0/g, '');
        const payload = raw.replace(/^204\s+Success\s*/, '').trim();

        if (!payload) {
          setChallenges([]);
        } else {
          const parsedList: Challenge[] = payload
            .split(';')
            .map((u) => u.trim())
            .filter(Boolean)
            .map((u) => ({ username: u }));

          setChallenges(parsedList);
        }

        setStatusBanner({
          text: `${res.code} command succeeded.`,
          type: 'success',
        });
      } else if (res.code === SUCCESS_CODE.CHALLENGE_ACCEPT) {
        const raw = (res.rawResponse || '').replace(/\0/g, '').trim();
        const target = raw.split(/\s+/)[4];

        setChallenges([]);
        setStatusBanner({
          text: `Challenge accepted${target ? ` (Opponent: ${target})` : ''}. Starting match...`,
          type: 'success',
        });
      } else if (res.code === SUCCESS_CODE.MOVE) {
        if (args.from && args.to) {
          setMyMoveValidated({ from: args.from, to: args.to });
        }
        setBoardLocked(false);
        return res.ok;
      } else {
        setStatusBanner({
          text: `${res.code} command succeeded.`,
          type: 'success',
        });
      }
    }
  };

  const handlePushMessage = (code: string | undefined, rawResponse: string) => {
    const raw = (rawResponse || '').replace(/\0/g, '').trim();
    console.log(raw);

    if (code === PUSH_CODE.CHALLENGE_ACCEPTED) {
      const target = raw.split(/\s+/)[3];
      setChallenges([]);
      setPushBanner(`${target || 'Opponent'} accepted your challenge!`);
    } else if (code === PUSH_CODE.MATCH_START) {
      const [, , , whiteUser, blackUser] = raw.split(/\s+/);
      if (!whiteUser || !blackUser) return;

      setActiveMatch({
        whiteUser,
        blackUser,
        myColor: username === whiteUser ? CHESS_SIDE.WHITE : CHESS_SIDE.BLACK,
      });
      setOpponentMove(null);
      setMyMoveValidated(null);
      setMatchResult(null);
      setChallenges(null);
      setOpponents(null);
      setPushBanner(
        `Match started against ${username === whiteUser ? blackUser : whiteUser}.`
      );
    } else if (code === PUSH_CODE.OPPONENT_MOVE) {
      const [, , , from, to] = raw.split(/\s+/);
      if (!from || !to) return;

      setOpponentMove({ from, to });
      setPushBanner(`Opponent moved from ${from} to ${to}.`);
    } else if (code === PUSH_CODE.MATCH_RESULT) {
      const [, , , whiteUser, blackUser, result, reason, score, logFile] =
        raw.split(/\s+/);

      setActiveMatch(null);
      setMyMoveValidated(null);
      setOpponentMove(null);

      setMatchResult({
        whiteUser,
        blackUser,
        result,
        reason,
        score: `${Number(score) || 0}`,
        logFile,
      });

      const scoreText = Number(score) > 0 ? ` (${score} pts)` : '';
      setPushBanner(`${whiteUser} ${result} by ${reason}${scoreText}.`);

      if (logFile) {
        downloadMatchLog(logFile);
      }
    } else {
      // Fallback for other pushes (e.g. 221 incoming challenge, 223 rejected)
      setPushBanner(raw);
    }
  };


  // Poll the server-push queue independently from normal TCP responses.
  useEffect(() => {
    if (!checkedAuth || !username) {
      return;
    }

    let isActive = true;
    let isPolling = false;
    const pollServerPush = async () => {
      if (!isActive || isPolling) {
        return;
      }

      isPolling = true;
      try {
        // Drain all currently queued pushes in order (e.g., 222 then 320)
        while (isActive) {
          const res = await getTcpServerPush(getSessionId());
          if (!isActive || !res.ok || !res.rawResponse) {
            break;
          }
          handlePushMessage(res.code, res.rawResponse);
        }
      } catch (error) {
        console.error('Error polling server push:', error);
      } finally {
        isPolling = false;
      }
    };

    void pollServerPush();

    const intervalId = setInterval(() => {
      void pollServerPush();
    }, 500);

    return () => {
      isActive = false;
      clearInterval(intervalId);
    };
  }, [checkedAuth, username]);

  const handleLogout = async () => {
    await sendTcpCommand(getSessionId(), 'LOGOUT');
    localStorage.removeItem('username');
    localStorage.removeItem('score');
    localStorage.removeItem('rank');
    localStorage.removeItem('tabSessionId');
    router.replace('/login');
  };

  if (!checkedAuth || !username) {
    return null;
  }

  return (
    <main className={styles.container}>
      <header className={styles.header}>
        <h1 className={styles.title}>Welcome, {username}</h1>
        <button onClick={handleLogout} className={styles.logoutBtn}>
          Logout
        </button>
      </header>

      {pushBanner && <p className={styles.pushBanner}>{pushBanner}</p>}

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
          boardLocked={boardLocked}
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
            setMyMoveValidated(null);
          }}
        />
      )}
    </main>
  );
}
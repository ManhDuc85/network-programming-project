'use client';

import { useEffect, useState } from 'react';
import { useRouter } from 'next/navigation';
import { sendTcpCommand } from '@/app/actions/serverActions';
import { Invitation } from '@/types/chess';
import styles from './page.module.scss';
import OpponentList, { Opponent } from '@/components/lobby/opponent-list/page';
import InvitationList from '@/components/lobby/invitations-list/page';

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
  const [invitations, setInvitations] = useState<Invitation[] | null>(null);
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
    const res = await sendTcpCommand(getSessionId(), command, args);

    if (!res.ok) {
      setStatusBanner({
        text: res.rawResponse || res.error || `${command} failed.`,
        type: 'error',
      });
      return;
    }

    if (command === 'GET_PLAYERS') {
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

    if (res.rawResponse) {
      setStatusBanner({ text: res.rawResponse, type: 'success' });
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
        <button onClick={() => handleCommand('GET_PLAYERS')} className={styles.primaryBtn}>
          Get Opponent List
        </button>
        <button onClick={() => handleCommand('GET_INVITATIONS')} className={styles.primaryBtn}>
          Get All Challenge Invitations
        </button>
      </div>

      <div className={styles.panelsGrid}>
        {opponents !== null && (
          <OpponentList
            opponents={opponents}
            currentUser={username}
            onClose={() => setOpponents(null)}
            onChallenge={(target) => handleCommand('SEND_CHALLENGE', { target })}
          />
        )}

        {invitations !== null && (
          <InvitationList
            invitations={invitations}
            onAccept={(inviteId, from) =>
              handleCommand('ACCEPT_CHALLENGE', { inviteId, from })
            }
          />
        )}
      </div>
    </main>
  );
}
'use client';

import { useEffect } from 'react';
import { useRouter } from 'next/navigation';
import { useSocket } from '@/context/SocketContext';
import styles from './page.module.scss';
import OpponentList from '@/components/lobby/opponent-list/page';
import InvitationList from '@/components/lobby/invitations-list/page';

export default function HomePage() {
  const router = useRouter();

  const { username, opponents, invitations, statusBanner, send, logout } = useSocket();

  useEffect(() => {
    if (!username) router.replace('/login');
  }, [username, router]);

  if (!username) return null;

  return (
    <main className={styles.container}>
      <header className={styles.header}>
        <h1 className={styles.title}>Welcome, {username}</h1>
        <button onClick={logout} className={styles.logoutBtn}>
          Logout
        </button>
      </header>

      {statusBanner && (
        <p
          className={`${styles.statusBanner} ${
            statusBanner.type === 'error' ? styles.error : ''
          }`}
        >
          {statusBanner.text}
        </p>
      )}

      <div className={styles.actions}>
        <button onClick={() => send('GET_OPPONENTS')} className={styles.primaryBtn}>
          Get Opponent List
        </button>
        <button onClick={() => send('GET_INVITATIONS')} className={styles.primaryBtn}>
          Get All Challenge Invitations
        </button>
      </div>

      <div className={styles.panelsGrid}>
        {opponents !== null && <OpponentList opponents={opponents} />}
        {invitations !== null && <InvitationList invitations={invitations} />}
      </div>
    </main>
  );
}
'use client';

import { useSocket } from '@/context/SocketContext';
import { Invitation } from '@/types/chess';
import styles from './page.module.scss';

export default function InvitationList({ invitations }: { invitations: Invitation[] }) {
  const { send } = useSocket();

  return (
    <section className={styles.panel}>
      <h2 className={styles.heading}>Challenge Invitations</h2>
      {invitations.length === 0 ? (
        <p className={styles.emptyText}>No pending invitations.</p>
      ) : (
        <ul className={styles.list}>
          {invitations.map((inv) => (
            <li key={inv.inviteId} className={styles.item}>
              <span className={styles.name}>{inv.from}</span>
              <button
                onClick={() => send('ACCEPT_CHALLENGE', { inviteId: inv.inviteId, from: inv.from })}
                className={styles.actionBtn}
              >
                Accept Challenge
              </button>
            </li>
          ))}
        </ul>
      )}
    </section>
  );
}
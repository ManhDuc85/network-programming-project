'use client';

import { Challenge } from '@shared/types/constants';
import styles from './page.module.scss';

interface InvitationListProps {
  challenges: Challenge[];
  onAccept: (challengerName: string) => void;
  onReject: (challengerName: string) => void;
  onClose?: () => void;
}

export default function InvitationList({
  challenges,
  onAccept,
  onReject,
  onClose,
}: InvitationListProps) {
  return (
    <div className={styles.overlay} onClick={onClose}>
      <section
        className={styles.squarePopup}
        role="dialog"
        aria-modal="true"
        aria-labelledby="invitation-heading"
        onClick={(event) => event.stopPropagation()}
      >
        <div className={styles.header}>
          <h2 id="invitation-heading" className={styles.heading}>
            Challenge Invitations
          </h2>
          {onClose && (
            <button className={styles.closeBtn} onClick={onClose} title="Close">
              ✕
            </button>
          )}
        </div>

        {challenges.length === 0 ? (
          <p className={styles.emptyText}>No pending invitations.</p>
        ) : (
          <div className={styles.scrollArea}>
            <table className={styles.table}>
              <thead>
                <tr>
                  <th className={styles.colName}>Player Name</th>
                  <th className={styles.colAction}>Actions</th>
                </tr>
              </thead>
              <tbody>
                {challenges.map((invitation) => (
                  <tr key={invitation.username}>
                    <td className={styles.nameCell}>
                      <span className={styles.nameText}>{invitation.username}</span>
                    </td>
                    <td className={styles.actionCell}>
                      <div className={styles.actionGroup}>
                        <button
                          className={styles.actionBtn}
                          onClick={() => onAccept(invitation.username)}
                        >
                          ACCEPT
                        </button>
                        <button
                          className={styles.actionBtn}
                          onClick={() => onReject(invitation.username)}
                        >
                          REJECT
                        </button>
                      </div>
                    </td>
                  </tr>
                ))}
              </tbody>
            </table>
          </div>
        )}
      </section>
    </div>
  );
}
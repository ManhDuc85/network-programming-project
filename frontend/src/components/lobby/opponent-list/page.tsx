'use client';

import { useState } from 'react';
import styles from './page.module.scss';

export interface Opponent {
  username: string;
  rank: number;
  score: number;
}

interface OpponentListProps {
  opponents: Opponent[];
  currentUser?: string;
  onChallenge: (target: string) => void;
  onClose: () => void;
}

export default function OpponentList({
  opponents,
  currentUser,
  onChallenge,
  onClose,
}: OpponentListProps) {
  const [sentTo, setSentTo] = useState<string | null>(null);

  return (
    <div className={styles.overlay} onClick={onClose}>
      <section className={styles.squarePopup} onClick={(e) => e.stopPropagation()}>
        <div className={styles.header}>
          <h2 className={styles.heading}>Opponent List</h2>
          <button className={styles.closeBtn} onClick={onClose} title="Close">
            ✕
          </button>
        </div>

        {opponents.length === 0 ? (
          <p className={styles.emptyText}>No players available.</p>
        ) : (
          <div className={styles.scrollArea}>
            <table className={styles.table}>
              <thead>
                <tr>
                  {/* Exact Column Order */}
                  <th className={styles.colRank}>Rank</th>
                  <th className={styles.colScore}>Score</th>
                  <th className={styles.colName}>Player Name</th>
                  <th className={styles.colAction}>Challenge</th>
                </tr>
              </thead>
              <tbody>
                {opponents.map((player) => {
                  const isSelf = player.username === currentUser;

                  return (
                    <tr
                      key={player.username}
                      className={`${styles.row} ${isSelf ? styles.selfRow : ''}`}
                    >
                      {/* 1. Rank Number */}
                      <td className={styles.rankCell}>#{player.rank}</td>

                      {/* 2. Score */}
                      <td className={styles.scoreCell}>{player.score}</td>

                      {/* 3. Player Name */}
                      <td className={styles.nameCell}>
                        <span className={styles.nameText}>{player.username}</span>
                        {isSelf && <span className={styles.youBadge}>(You)</span>}
                      </td>

                      {/* 4. Challenge Button */}
                      <td className={styles.actionCell}>
                        <button
                          disabled={isSelf || sentTo === player.username}
                          onClick={() => {
                            if (!isSelf) {
                              setSentTo(player.username);
                              onChallenge(player.username);
                            }
                          }}
                          className={`${styles.actionBtn} ${isSelf ? styles.selfBtn : ''}`}
                        >
                          {isSelf ? 'You' : sentTo === player.username ? 'Sent...' : 'Challenge'}
                        </button>
                      </td>
                    </tr>
                  );
                })}
              </tbody>
            </table>
          </div>
        )}
      </section>
    </div>
  );
}
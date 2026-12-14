'use client';

import { useState } from 'react';
import styles from './page.module.scss';

interface OpponentListProps {
  opponents: string[];
  onChallenge: (target: string) => void;
}

export default function OpponentList({ opponents, onChallenge }: OpponentListProps) {
  const [sentTo, setSentTo] = useState<string | null>(null);

  return (
    <section className={styles.panel}>
      <h2 className={styles.heading}>Available Opponents</h2>
      {opponents.length === 0 ? (
        <p className={styles.emptyText}>No opponents online.</p>
      ) : (
        <ul className={styles.list}>
          {opponents.map((name) => (
            <li key={name} className={styles.item}>
              <span className={styles.name}>{name}</span>
              <button
                disabled={sentTo === name}
                onClick={() => {
                  setSentTo(name);
                  onChallenge(name);
                }}
                className={styles.actionBtn}
              >
                {sentTo === name ? 'Sent...' : 'Challenge'}
              </button>
            </li>
          ))}
        </ul>
      )}
    </section>
  );
}
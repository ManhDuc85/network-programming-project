'use client';

import { useState } from 'react';
import Link from 'next/link';
import { useSocket } from '@/context/SocketContext';
import styles from './page.module.scss';

export default function RegisterPage() {
  const { send, statusBanner } = useSocket();
  const [username, setUsername] = useState('');
  const [password, setPassword] = useState('');
  const [confirm, setConfirm] = useState('');
  const [localError, setLocalError] = useState('');

  const handleSubmit = (e: React.FormEvent) => {
    e.preventDefault();
    setLocalError('');
    if (password !== confirm) {
      setLocalError('Passwords do not match.');
      return;
    }
    send('REGISTER', { username: username.trim(), password });
  };

  const activeBanner = localError
    ? { text: localError, type: 'error' as const }
    : statusBanner;

  return (
    <main className={styles.container}>
      <div className={styles.card}>
        <h1 className={styles.title}>♞ Create Account</h1>

        {activeBanner && (
          <p
            className={`${styles.statusBanner} ${
              activeBanner.type === 'error' ? styles.error : styles.success
            }`}
          >
            {activeBanner.text}
          </p>
        )}

        <form onSubmit={handleSubmit} className={styles.form}>
          <input
            type="text"
            placeholder="Choose a username"
            value={username}
            onChange={(e) => setUsername(e.target.value)}
            className={styles.input}
            required
          />
          <input
            type="password"
            placeholder="Password"
            value={password}
            onChange={(e) => setPassword(e.target.value)}
            className={styles.input}
            required
          />
          <input
            type="password"
            placeholder="Confirm password"
            value={confirm}
            onChange={(e) => setConfirm(e.target.value)}
            className={styles.input}
            required
          />
          <button type="submit" className={styles.submitBtn}>
            Register
          </button>
        </form>

        <p className={styles.footerText}>
          Already have an account?{' '}
          <Link href="/login" className={styles.link}>
            Login
          </Link>
        </p>
      </div>
    </main>
  );
}
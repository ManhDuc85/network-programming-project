'use client';

import { useState } from 'react';
import Link from 'next/link';
import { useSocket } from '@/context/SocketContext';
import styles from './page.module.scss';

export default function LoginPage() {
  const { send, statusBanner } = useSocket();
  const [username, setUsername] = useState('');
  const [password, setPassword] = useState('');

  const handleSubmit = (e: React.FormEvent) => {
    e.preventDefault();
    send('LOGIN', { username: username.trim(), password });
  };

  return (
    <main className={styles.container}>
      <div className={styles.card}>
        <h1 className={styles.title}>♞ Chess Arena — Login</h1>

        {statusBanner && (
          <p
            className={`${styles.statusBanner} ${
              statusBanner.type === 'error' ? styles.error : styles.success
            }`}
          >
            {statusBanner.text}
          </p>
        )}

        <form onSubmit={handleSubmit} className={styles.form}>
          <input
            type="text"
            placeholder="Username"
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
          <button type="submit" className={styles.submitBtn}>
            Login
          </button>
        </form>

        <p className={styles.footerText}>
          No account?{' '}
          <Link href="/register" className={styles.link}>
            Register
          </Link>
        </p>
      </div>
    </main>
  );
}
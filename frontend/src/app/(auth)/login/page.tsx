'use client';

import { useState } from 'react';
import Link from 'next/link';
import { useRouter } from 'next/navigation';
import { sendTcpCommand } from '@/app/actions/serverActions';
import styles from './page.module.scss';

export default function LoginPage() {
  const router = useRouter();
  const [username, setUsername] = useState('');
  const [password, setPassword] = useState('');
  const [error, setError] = useState('');
  const [loading, setLoading] = useState(false);

  const handleSubmit = async (e: React.FormEvent) => {
    e.preventDefault();
    setError('');
    setLoading(true);

    try {
      let sessionId = localStorage.getItem('tabSessionId');
      if (!sessionId) {
        sessionId = crypto.randomUUID();
        localStorage.setItem('tabSessionId', sessionId);
      }

      const trimmedUser = username.trim();
      const res = await sendTcpCommand(sessionId, 'LOGIN', {
        username: trimmedUser,
        password,
      });

      if (!res.ok) {
        setError(res.rawResponse || res.error || 'Failed to send LOGIN command.');
        return;
      }

      // Parse "101 Success Login successful <score> <rank>"
      const parts = (res.rawResponse || '').trim().split(/\s+/);
      const score = parts[4] ?? '500';
      const rank = parts[5] ?? '1';

      localStorage.setItem('username', trimmedUser);
      localStorage.setItem('score', score);
      localStorage.setItem('rank', rank);

      router.push('/');
    } finally {
      setLoading(false);
    }
  };

  return (
    <main className={styles.container}>
      <div className={styles.card}>
        <h1 className={styles.title}>♞ Chess Arena — Login</h1>

        {error && <p className={`${styles.statusBanner} ${styles.error}`}>{error}</p>}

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
          <button type="submit" className={styles.submitBtn} disabled={loading}>
            {loading ? 'Logging in...' : 'Login'}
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
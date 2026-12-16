'use client';

import { useState } from 'react';
import Link from 'next/link';
import { useRouter } from 'next/navigation';
import { sendTcpCommand } from '@/app/actions/serverActions';
import styles from './page.module.scss';

export default function RegisterPage() {
  const router = useRouter();
  const [username, setUsername] = useState('');
  const [password, setPassword] = useState('');
  const [confirm, setConfirm] = useState('');
  const [banner, setBanner] = useState<{ text: string; type: 'error' | 'success' } | null>(null);
  const [loading, setLoading] = useState(false);

  const handleSubmit = async (e: React.FormEvent) => {
    e.preventDefault();
    setBanner(null);

    if (password !== confirm) {
      setBanner({ text: 'Passwords do not match.', type: 'error' });
      return;
    }

    setLoading(true);
    try {
      let sessionId = localStorage.getItem('tabSessionId');
      if (!sessionId) {
        sessionId = crypto.randomUUID();
        localStorage.setItem('tabSessionId', sessionId);
      }

      const res = await sendTcpCommand(sessionId, 'REGISTER', {
        username: username.trim(),
        password,
      });

      if (!res.ok) {
        setBanner({
          text: res.rawResponse || res.error || 'Registration failed.',
          type: 'error',
        });
        return;
      }

      setBanner({
        text: res.rawResponse || '100 Success Registration successful',
        type: 'success',
      });

      setTimeout(() => router.push('/login'), 800);
    } finally {
      setLoading(false);
    }
  };

  return (
    <main className={styles.container}>
      <div className={styles.card}>
        <h1 className={styles.title}>♞ Create Account</h1>

        {banner && (
          <p
            className={`${styles.statusBanner} ${
              banner.type === 'error' ? styles.error : styles.success
            }`}
          >
            {banner.text}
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
          <button type="submit" className={styles.submitBtn} disabled={loading}>
            {loading ? 'Registering...' : 'Register'}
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
# ♞ Chess Arena — Network Programming Project

A multiplayer PvP Western Chess web application built on a **multithreaded POSIX TCP C server** (`server.c`), a **native C TCP client library** (`client.so`), and a **Next.js (App Router) + TypeScript** frontend connected directly via **`koffi` Foreign Function Interface (FFI)**.

---

## Architecture Overview

Instead of re-implementing networking in JavaScript, the Next.js server runtime loads the compiled C client (`backend/client.so`) natively via `koffi`. Each browser session maintains an isolated POSIX TCP socket (`int sock`) connected directly to the remote or local C TCP server using a custom `\r\n`-delimited 3-digit response protocol.

```text
┌──────────────────────┐       Server Actions       ┌──────────────────────────┐
│   Browser (Next.js)  │ ─────────────────────────► │   Next.js Node Runtime   │
│  Login / Register /  │ ◄───────────────────────── │    (serverActions.ts)    │
│    Lobby / Board     │   { ok, code, rawResponse } └────────────┬─────────────┘
└──────────────────────┘                                         │ koffi FFI
                                                                 ▼
┌──────────────────────┐      TCP SOCK_STREAM       ┌──────────────────────────┐
│   C TCP Server       │ ◄───────────────────────── │   backend/client.so      │
│  (backend/server.c)  │ ─────────────────────────► │ (connect / send / read)  │
└──────────────────────┘    "101 Success ...\r\n"   └──────────────────────────┘
```

## Step-by-Step Setup & Running Guide

### Step 1: Build the C Backend (`backend/`)

Navigate to the `backend/` directory, ensure `player_list.txt` and `Makefile` exists, and compile both the TCP server executable and the shared C client library:

```bash
make
```
Verify that `player_list.txt`, `server`, and `client.so` are present inside `backend/`.

---

### Step 2: Start the TCP Server (Terminal)

Run `server` from inside the `backend/` directory so it finds `player_list.txt` in its current working directory:

```bash
./server 5500
```

**Expected output:**a
```text
Accounts loaded successfully.
Chess Server running on port 5500
```

---

### Step 3: Configure the Frontend

1. **Set the target server IP and port in `frontend/.env`:**
   ```env
   CHESS_SERVER_IP=127.0.0.1
   CHESS_SERVER_PORT=5500
   ```
   > **LAN / Online Play:** Replace `127.0.0.1` with the host machine's LAN IP address (e.g., `172.18.37.40`). Restart Next.js whenever `.env` changes.

2. **Install dependencies:**
   ```bash
   npm install
   ```

---

### Step 4: Start the Next.js Frontend (Terminal)

```bash
cd frontend
npm run dev
```

**Expected output:**
```text
▲ Next.js 16.x (Turbopack)
- Local: http://localhost:3000
✓ Ready
```
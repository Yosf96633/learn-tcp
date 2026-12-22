# learn-tcp

A hands-on exploration of TCP server concurrency architectures in C++ on Linux, moving from a naive process-per-connection model to modern scalable architectures, backed by empirical memory and process benchmarks.

## Why this repository?

Most socket tutorials stop at a single-client toy example (`socket` → `bind` → `listen` → `accept`). In real backend systems, the **concurrency architecture** determines whether a server can handle thousands or millions of concurrent connections.

This repository implements each architecture from scratch, stresses it with concurrent clients using a Python automation driver, and measures the exact system cost (process count, RSS memory, file descriptors) before moving to the next architecture.

## Architectures & Roadmap

| Stage | Architecture | Concurrency Model | Status |
| :--- | :--- | :--- | :--- |
| **01** | [Process-per-connection](./01-process-per-connection/) | `fork()` per client connection | ✅ Completed |
| **02** | Thread pool | Fixed worker threads + shared queue | 🚧 Planned |
| **03** | Event loop (`epoll`) | Single/few threads, non-blocking I/O | 🚧 Planned |

## Repository Structure

```text
learn-tcp/
├── 01-process-per-connection/
│   ├── server.cpp              # Fork-per-connection TCP server
│   ├── client.cpp              # TCP client (interactive + --once stress mode)
│   ├── stress.py               # Python script to spawn N concurrent clients
│   └── 01-fork-baseline.md     # Benchmark report (100 & 1000 connections)
├── .gitignore
└── README.md
```

## Stage 01: Process-per-Connection (Baseline)

### How it works
1. Parent process creates a listening TCP socket (`socket`, `bind`, `listen`).
2. Parent loops on `accept()`.
3. For each incoming client, the parent calls `fork()`.
4. The child closes the listening socket, handles `recv()`/`send()` for that single client, and exits with `_exit(0)`.
5. The parent closes its copy of `client_fd` and goes back to `accept()`.

### Benchmark Results

Tested on Linux Mint (`x86_64`) using `127.0.0.1:8080` with clients holding connections open for 30 seconds:

| Concurrent Connections | Server Processes | Total Server RSS | RSS per Connection |
| :--- | :--- | :--- | :--- |
| **100** | ~106 | ~112 MB | ~1 MB |
| **1,000** | ~1,006 | ~1.05 GB | ~1 MB |

**Key Takeaway:**
- Process-per-connection scales linearly at **~1 MB of RAM per concurrent connection** (for idle processes blocked in `recv()`).
- At 10,000 connections, memory reaches ~10 GB; at 100,000 connections, it is not feasible on a single machine.
- Context-switching and scheduler overhead grow linearly with process count.

👉 **[Read the full Stage 01 Benchmark Report](./01-process-per-connection/01-fork-baseline.md)**

## Getting Started (Stage 01)

### Prerequisites
- Linux (tested on Linux Mint)
- `g++` (C++17 or later)
- `python3`
- `netcat` (`nc`) for manual testing

### Build & Run

```bash
cd 01-process-per-connection

# Compile server and client
g++ server.cpp -o server
g++ client.cpp -o client
```

**Terminal 1 — Start the server:**
```bash
./server
```

**Terminal 2 — Test manually with the C++ client:**
```bash
./client
```

**Terminal 2 — Or run the automated stress test (1000 clients holding for 30s):**
```bash
python3 stress.py -n 1000 -t 30
```

**Terminal 3 — Observe server process count and memory:**
```bash
# Count server processes (parent + children)
ps aux | grep './server' | grep -v grep | wc -l

# Sum total RSS memory (KB)
ps -C server -o pid,rss --no-headers | awk '{sum+=$2} END {print "total RSS KB:", sum}'

# View process tree
pstree -p $(pgrep -x server | head -1)
```

## Environment

- **OS:** Linux Mint (x86_64)
- **Compiler:** `g++`
- **Client Stress Driver:** Python 3
- **Network Interface:** Loopback (`127.0.0.1`)
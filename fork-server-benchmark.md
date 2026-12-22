# Fork-Per-Connection Server: Empirical Cost Analysis

## Overview

This report measures the memory and process cost of a **process-per-connection** TCP server architecture on Linux Mint (x86_64), tested at 100 and 1000 concurrent connections.

The goal: establish an empirical baseline for why process-per-connection does not scale, and provide a "before" measurement for comparison against thread-pool and event-loop architectures.

---

## Test Environment

| Item | Value |
|---|---|
| OS | Linux Mint (x86_64) |
| Server | `./server` — `socket() → bind() → listen() → accept() → fork()` per connection |
| Client | `./client --once --hold <N>` — connects, sends one message, holds connection open |
| Stress driver | `stress.py -n <count> -t <hold>` — launches N client processes in parallel |
| Port | `127.0.0.1:8080` (loopback) |
| `ulimit -u` (max user processes) | 55,973 |
| `ulimit -n` (max open files, soft) | 1,024 |

**Server behavior under test:** parent process `accept()`s, `fork()`s a child per connection; child closes the listening socket, runs a `recv()`/`send()` loop for its one client, then `_exit(0)`.

**Observation window:** measurements taken while all client connections were held in `ESTABLISHED` state.

---

## Test Case 1: 100 Concurrent Connections

**Command:**
```bash
python3 stress.py -n 100 -t 30
```

**Measurements:**

| Metric | Value |
|---|---|
| Server process count | 106 |
| Total server RSS | 112,148 KB (~112 MB) |
| Approx. RSS per connection | ~1 MB |
| Client process count | ~100 |

**Interpretation:** 1 parent + ~105 forked children. Total memory scales linearly with connection count at approximately 1 MB per connection.

---

## Test Case 2: 1000 Concurrent Connections

**Command:**
```bash
python3 stress.py -n 1000 -t 30
```

**Measurements:**

| Metric | Value |
|---|---|
| Server process count | 1,006 |
| Total server RSS | 1,075,540 KB (~1.05 GB) |
| Approx. RSS per connection | ~1 MB |
| Client process count | 1,000 |
| `ulimit -u` | 55,973 (not hit) |
| `ulimit -n` | 1,024 (soft limit — see note below) |

**Process tree (excerpt):**
```
server(355647)-+-server(376251)
               |-server(376253)
               |-server(376256)
               |-server(376258)
               |-server(376260)
               ...
```

**Interpretation:** 1 parent + ~1005 children. The parent spawns one child per accepted connection; `pstree` confirms the parent-child relationship.

---

## Summary Comparison

| Connections | Server processes | Total RSS | RSS per connection |
|---|---|---|---|
| 100 | ~106 | ~112 MB | ~1 MB |
| 1,000 | ~1,006 | ~1.05 GB | ~1 MB |

**Scaling behavior: linear.** Both process count and memory grow 1:1 with concurrent connections.

---

## Key Findings

### 1. The cost is ~1 MB per concurrent connection

Measured at both 100 and 1000 connections, the per-process RSS is consistently around 1 MB for an idle child blocked in `recv()`. This is the **floor** — under real load with data flowing, it grows.

The 1 MB consists of:
- Process stack (virtual reservation ~8 MB; RSS grows as touched)
- Page tables (per-process, scale with memory usage)
- Kernel `task_struct` and scheduler entries
- glibc / dynamic loader state
- Code pages (shared, but counted in RSS)

### 2. Process creation overhead

`fork()` copies page tables and allocates a new `task_struct` for each connection. Measured in tens to hundreds of microseconds per fork — acceptable at 1000, prohibitive at 100,000+.

### 3. Scheduler pressure

At 1000 connections, the system is juggling ~1000 runnable processes. Each `recv()`/`send()` may involve a context switch. CPU cache is thrashed because each process has a different working set. This is the "system felt sluggish" factor — not measured quantitatively here, but observable during the test.

### 4. File descriptor limit is a hidden ceiling

`ulimit -n` is **1,024** (soft limit). The fork model survived 1000 connections because:
- The **parent** closes `client_fd` after `fork()`, so it holds only `socket_fd` + transient fds.
- Each **child** holds only its own `client_fd` (~3–4 fds total).

So the fd limit is **per-process**, and no single process exceeded it.

**However:** a thread-pool or event-loop server handling 1000 connections in a *single process* would need ~1000 fds in that one process — hitting the 1024 soft limit at ~1020 connections. This is why event-loop servers (Nginx, Redis) require `ulimit -n` raised (e.g. `65535`) as a prerequisite. Worth noting for the next architecture.

---

## Scaling Extrapolation

| Concurrent connections | Fork model total RSS | Feasibility |
|---|---|---|
| 1,000 | ~1 GB | Works, but expensive |
| 10,000 | ~10 GB | Tight on typical hardware |
| 100,000 | ~100 GB | **Not feasible on one machine** |
| 1,000,000 | ~1 TB | Impossible |

---

## Why This Matters for Backend Architecture

The measured 1 MB/connection cost is paid **per concurrent connection**, not per request. The distinction matters:

- **Short-lived connections** (HTTP/1.0, request-response): process exits quickly, cost is transient. Fork model is less catastrophic.
- **Long-lived connections** (HTTP/1.1 keep-alive, HTTP/2, WebSocket, database connections): cost is paid continuously. This is where the fork model fails.

Modern backends default to long-lived connections (keep-alive is standard in HTTP/1.1 and HTTP/2), which is why scalable systems use:

| Architecture | Cost per connection | Representative systems |
|---|---|---|
| Process-per-connection | ~1 MB (full process) | Apache `prefork`, PHP-FPM |
| Thread-per-connection | ~8 KB–1 MB (stack + TLS) | Early Java servers |
| Thread pool | Fixed threads, queued connections | Apache `worker` MPM, Tomcat |
| Event loop (`epoll`) | ~few KB (socket buffers only) | Nginx, Redis, Node.js |

The progression **process → thread → thread pool → event loop** reduces cost per connection while increasing architectural complexity.

---

## Baseline for Next Architecture

> **Fork model @ 1000 connections: 1,006 processes, ~1.05 GB RSS, ~1 MB/connection.**

**Thread pool target:** ~8 worker threads, ~10 MB total RSS, same 1000 concurrent connections.

**Event loop target:** 1–4 threads, memory dominated by per-connection socket buffers (a few KB each), CPU scheduling flat regardless of connection count.

---

## Reproduction Steps

**Terminal 1 — start server:**
```bash
./server
```

**Terminal 2 — run stress:**
```bash
python3 stress.py -n 1000 -t 30
```

**Terminal 3 — observe:**
```bash
# server process count
ps aux | grep './server' | grep -v grep | wc -l

# total RSS
ps -C server -o pid,rss --no-headers | awk '{sum+=$2} END {print "total RSS KB:", sum}'

# process tree (use -x, not -f, to avoid matching other processes)
pstree -p $(pgrep -x server | head -1)

# client process count
ps aux | grep './client' | grep -v grep | wc -l

# system limits
ulimit -u
ulimit -n
```

---

## Notes and Caveats

- **RSS per process is idle cost.** The child sits blocked in `recv()` with no data flowing. Under active load (large transfers, many messages), RSS grows.
- **`pgrep -f './server'` matched VS Code** (`code`) in an earlier run because the command line contained the substring. Use `pgrep -x server` (exact process name match) or `pgrep -f '^\./server$'`.
- **1000 connections did not hit `ulimit -u`** (55,973). It also did not hit `ulimit -n` because fd limits are per-process and each child holds only a few fds. A single-process architecture serving 1000 connections *would* hit `ulimit -n = 1024`.
- **Measurements are from a single run.** RSS fluctuates slightly run-to-run; the ~1 MB/connection figure is consistent across both test cases.
# Thread Pool Server: Empirical Cost Analysis

## Overview

This report measures the memory and process cost of a **fixed-size thread pool** TCP server architecture, compared directly against the Stage 01 process-per-connection (`fork`) baseline.

Goal: Prove that replacing process-per-connection with a fixed worker pool + shared queue drops per-connection memory cost from ~1 MB/connection to a flat baseline regardless of connection bursts.

---

## Test Environment

- **OS:** Linux Mint (x86_64)
- **Server:** `./server` — `socket() → bind() → listen() → accept()` pushes `client_fd` to `std::queue<int>`, 8 worker threads pop and handle `recv`/`send`
- **Concurrency Primitive:** `std::thread`, `std::mutex`, `std::condition_variable`
- **Client:** `./client --once --hold 30`
- **Stress Driver:** `python3 stress.py -n 1000 -t 30`
- **Listen Backlog:** 128

---

## Test Case: 1000 Concurrent Client Burst

**Command:**
```bash
python3 stress.py -n 1000 -t 30
```

**Server Measurements:**

| Metric | Value |
|---|---|
| Server processes | **1** |
| Server threads (`nlwp`) | **9** (1 main + 8 workers) |
| Total server RSS | **3,744 KB (~3.7 MB)** |
| Queue payload for 1,000 fds | ~4 KB (1,000 × `int`) |

**Observation commands used:**
```bash
ps -C server -o pid,rss --no-headers | awk '{sum+=$2} END {print "total RSS KB:", sum}'
ps -o nlwp= -p $(pgrep -x server)
```

*(Note: `ps aux | grep './server'` can match unrelated processes whose command line contains that substring. `ps -C server` and `pgrep -x server` match the exact binary name.)*

---

## Direct Comparison: Fork vs. Thread Pool

| Metric (1,000 connections) | Stage 01: Fork | Stage 02: Thread Pool | Improvement |
|---|---|---|---|
| Server processes | ~1,006 | **1** | 1,005× fewer |
| Server threads | ~1,006 | **9** | Fixed |
| Total RSS | ~1,075,540 KB (~1.05 GB) | **3,744 KB (~3.7 MB)** | **~287× less RAM** |
| Per-connection memory | ~1 MB | ~few bytes (queued `int` fd) | Flat |

---

## Key Findings

1. **Memory is no longer 1:1 with connections.**  
   All 8 workers share one address space. The 1,000 connections cost only a queue of integers (~4 KB) plus kernel socket buffers.

2. **Thread count is bounded.**  
   Whether 100 or 100,000 clients connect, the server stays at 9 threads (main + 8 workers).

3. **Why the queue emptied fast:**  
   In this test, the client sends one message, receives `"Got it\n"`, and then sleeps. The server replies and closes `client_fd` immediately, freeing the worker to handle the next connection. This measures **burst accept + request/response throughput**, not 1,000 simultaneously active long-lived sessions.

---

## Trade-offs and Next Bottleneck

- **Blocking I/O per worker:** A worker is occupied while inside `recv()` / `send()`. If 8 clients hold idle open connections without sending data, all 8 workers block and the 9th client waits in the queue.
- **To support 1,000 truly simultaneous long-lived active connections** without stalling workers, the next step is **non-blocking I/O + `epoll` event loop** (Stage 03), where one or a few threads monitor thousands of fds.

---

## Reproduction

```bash
cd 02-thread-pool
g++ server.cpp -o server -pthread
g++ client.cpp -o client
./server
# in another terminal:
python3 stress.py -n 1000 -t 30
# in a third terminal:
ps -C server -o pid,rss --no-headers | awk '{sum+=$2} END {print "total RSS KB:", sum}'
ps -o nlwp= -p $(pgrep -x server)
```
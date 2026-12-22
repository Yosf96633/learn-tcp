#!/usr/bin/env python3
import subprocess
import time
import argparse
import signal
import sys

CLIENT_BIN = "./client"

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("-n", "--count", type=int, default=10,
                        help="number of concurrent client processes")
    parser.add_argument("-t", "--hold", type=float, default=5.0,
                        help="not used by client binary yet, kept for reference")
    args = parser.parse_args()

    procs = []
    for i in range(args.count):
        p = subprocess.Popen(
            [CLIENT_BIN],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
        )
        procs.append(p)
        print(f"[launcher] started client {i} pid={p.pid}")
        time.sleep(0.01)  # small stagger

    print(f"\n{args.count} clients started. Watch the server:")
    print("  ps aux | grep './server' | grep -v grep | wc -l")
    print("  pstree -p $(pgrep -f './server' | head -1)")
    print("\nPress Ctrl+C to kill all clients.\n")

    try:
        for p in procs:
            p.wait()
    except KeyboardInterrupt:
        print("\nTerminating clients...")
        for p in procs:
            p.terminate()
        for p in procs:
            try:
                p.wait(timeout=2)
            except subprocess.TimeoutExpired:
                p.kill()
        sys.exit(0)

if __name__ == "__main__":
    main()
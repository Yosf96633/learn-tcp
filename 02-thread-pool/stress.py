#!/usr/bin/env python3
import subprocess
import time
import argparse
import random
import sys

CLIENT_BIN = "./client"

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("-n", "--count", type=int, default=10,
                        help="number of client processes to launch")
    parser.add_argument("-t", "--hold", type=float, default=0.0,
                        help="seconds each client holds its connection (passed to --hold)")
    args = parser.parse_args()

    procs = []
    start = time.time()

    for i in range(args.count):
        number = str(random.randint(1, 50))
        p = subprocess.Popen(
            [CLIENT_BIN, "--once", "--hold", str(int(args.hold)), "--msg", number],
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
        )
        procs.append((i, number, p))
        time.sleep(0.01)  # small stagger

    print(f"[launcher] started {args.count} clients")

    try:
        ok = 0
        for i, number, p in procs:
            out, _ = p.communicate()
            if "Server replied:" in out:
                ok += 1
            if p.returncode != 0:
                print(f"[client {i}] sent {number}, failed:\n{out.strip()}")
        elapsed = time.time() - start
        print(f"\n{ok}/{args.count} requests answered in {elapsed:.2f}s")
    except KeyboardInterrupt:
        print("\nTerminating clients...")
        for _, _, p in procs:
            p.terminate()
        sys.exit(0)

if __name__ == "__main__":
    main()
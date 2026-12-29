#!/usr/bin/env python3
"""Finta LSC Sync Box: riceve UDP RAW e mostra le zone. Uso: ricevitore.py [--port 5568] [--zones 28]
[--order BRG] [--seconds 0] [--quiet]. Come il firmware, scarta i pacchetti di lunghezza diversa."""
import argparse, socket, sys, time

p = argparse.ArgumentParser()
p.add_argument("--port", type=int, default=5568); p.add_argument("--zones", type=int, default=28)
p.add_argument("--order", default="BRG"); p.add_argument("--seconds", type=float, default=0)
p.add_argument("--bind", default="0.0.0.0"); p.add_argument("--quiet", action="store_true")
a = p.parse_args()
pos = [a.order.upper().index(c) for c in "RGB"]
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.bind((a.bind, a.port)); s.settimeout(0.5)
print(f"in ascolto su {a.bind}:{a.port}, attesi {a.zones * 3} byte", flush=True)
start = win = time.monotonic(); good = bad = n = 0; gaps = []; tutti = []; last = None
try:
    while not a.seconds or time.monotonic() - start < a.seconds:
        try: d, _ = s.recvfrom(4096)
        except socket.timeout: d = None
        t = time.monotonic()
        if d is not None:
            if len(d) != a.zones * 3: bad += 1; continue
            good += 1; n += 1
            if last: gaps.append(t - last); tutti.append((t - last) * 1000)
            last = t
        if t - win >= 1:
            row = ""
            if d and not a.quiet:
                row = " " + "".join("\033[48;2;%d;%d;%dm  " % tuple(d[i + k] for k in pos) for i in range(0, len(d), 3)) + "\033[0m"
            print(f"{n / (t - win):5.1f} pacchetti/s, pausa max {max(gaps, default=0) * 1000:.0f} ms, scartati {bad}{row}", flush=True)
            win = t; n = 0; gaps = []
except KeyboardInterrupt: pass
print(f"totale {good} validi, {bad} scartati")
if tutti:
    v = sorted(tutti); q = lambda f: v[min(len(v) - 1, int(len(v) * f))]
    print(f"intervallo ms: medio {sum(v) / len(v):.1f}, mediano {q(.5):.1f}, 95% {q(.95):.1f}, 99% {q(.99):.1f}, massimo {v[-1]:.1f}; oltre 50 ms: {sum(x > 50 for x in v)}")

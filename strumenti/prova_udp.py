#!/usr/bin/env python3
"""Invia alla box colori UDP RAW come fara' la TV: 28 zone, 84 byte, 60 al secondo.  prova_udp.py IP [secondi]"""
import colorsys, socket, sys, time

ip, secs = sys.argv[1], float(sys.argv[2]) if len(sys.argv) > 2 else 60
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
t0 = time.monotonic()
for n in range(int(secs * 60)):
    pkt = bytearray()
    for z in range(28):
        r, g, b = (int(255 * c) for c in colorsys.hsv_to_rgb((z / 28 + n / 300) % 1, 1, 0.5))
        pkt += bytes((b, r, g))        # la striscia originale vuole BRG
    s.sendto(pkt, (ip, 5568))
    time.sleep(max(0, t0 + (n + 1) / 60 - time.monotonic()))
print(f"inviati {n + 1} pacchetti in {time.monotonic() - t0:.1f} s")

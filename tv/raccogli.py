#!/usr/bin/env python3
"""Raccoglie immagini dal TCL mentre si gioca, per mettere a punto gli effetti. Gira sul PC o su un altro Linux di casa.
Uso: raccogli.py --tv IP --ingresso N [--dir raccolta] [--ogni 5000] [--fps 30] [--minuti 0] [--max-gb 10]
--ogni: millisecondi fra le immagini grandi. 5000 va bene per i lampi, 1000 per leggere le stelle.
--ingresso: numero ActiveSrc della console (HDMI1 = 10, HDMI2 = 11, HDMI3 = 12; 0 = qualsiasi).
Copia sulla TV il programma con il nome tvreg, separato da quello dei colori, e lo toglie alla fine.
Ogni sessione contiene piccole.gz (immagini 64x36 a --fps, per rivedi.py) e le immagini grandi.
Le sorgenti protette non vengono registrate. Le immagini restano su questo computer."""
import argparse, datetime, gzip, signal, struct, subprocess, sys, zlib
from pathlib import Path

TESTA = struct.Struct("<4sHHIIq"); TV = "/data/local/tmp/tvreg"

def leggi(f):
    """Immagini una alla volta: (tipo, larghezza, altezza, microsecondi, rgb). Una coda tronca viene ignorata."""
    while len(t := f.read(TESTA.size)) == TESTA.size:
        m, w, h, tipo, _, us = TESTA.unpack(t)
        if m != b"FAMR" or not (0 < w <= 640 and 0 < h <= 360 and tipo < 3): raise ValueError("flusso non riconosciuto")
        if len(d := f.read(w * h * 3)) < w * h * 3: return
        yield tipo, w, h, us, d

def salva(percorso, w, h, rgb):
    try:
        from PIL import Image
        f = percorso.with_suffix(".jpg"); Image.frombytes("RGB", (w, h), rgb).save(f, quality=92, subsampling=0)
    except ImportError:
        c = lambda n, d: struct.pack(">I", len(d)) + n + d + struct.pack(">I", zlib.crc32(n + d))
        righe = b"".join(b"\0" + rgb[y * w * 3:(y + 1) * w * 3] for y in range(h)); f = percorso.with_suffix(".png")
        f.write_bytes(b"\x89PNG\r\n\x1a\n" + c(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + c(b"IDAT", zlib.compress(righe, 1)) + c(b"IEND", b""))
    return f.stat().st_size

def uguali(a, b):
    """Quasi la stessa immagine (menu fermo, pausa): confronta un campione di punti."""
    if a is None or len(a) != len(b): return False
    x, y = a[::997], b[::997]; return sum(abs(i - j) for i, j in zip(x, y)) < 2 * len(x)

def raccogli(flusso, cartella, max_byte):
    cartella.mkdir(parents=True); n = [0, 0, 0]; pause = []; ultimo = None; scritti = 0; prima = {}; piccole = cartella / "piccole.gz"
    with gzip.open(piccole, "wb", compresslevel=1) as z:
        for tipo, w, h, us, d in leggi(flusso):
            if tipo == 0:
                z.write(TESTA.pack(b"FAMR", w, h, 0, 0, us) + d); n[0] += 1
                if ultimo is not None: pause.append(us - ultimo)
                ultimo = us
                if n[0] % 600: continue
            elif uguali(prima.get(tipo), d): continue
            else:
                prima[tipo] = d; n[tipo] += 1
                scritti += salva(cartella / f"{us:015d}_{'intera' if tipo == 1 else 'angolo'}", w, h, d)
            if scritti + piccole.stat().st_size > max_byte: print("spazio massimo raggiunto"); break
    if pause:
        lente = sum(p for p in pause if p > 100000) / sum(pause); print(f"intervallo mediano fra le piccole {sorted(pause)[len(pause) // 2] / 1000:.0f} ms, tempo con buchi oltre 100 ms {lente:.0%}")
        if lente > .1: print("ATTENZIONE: troppi buchi, questa sessione non vale per esplosioni e lampi")
    return n

def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--tv", required=True); p.add_argument("--ingresso", type=int, required=True)
    p.add_argument("--dir", type=Path, default=Path("raccolta")); p.add_argument("--ogni", type=int, default=5000)
    p.add_argument("--fps", type=int, default=30); p.add_argument("--minuti", type=float, default=0); p.add_argument("--max-gb", type=float, default=10)
    a = p.parse_args(); adb = ["adb", "-s", f"{a.tv}:5555"]
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(0))
    subprocess.run(["adb", "connect", f"{a.tv}:5555"], check=True, stdout=subprocess.DEVNULL)
    usati = sum(f.stat().st_size for f in a.dir.rglob("*") if f.is_file()) if a.dir.exists() else 0
    if usati >= a.max_gb * 1e9: sys.exit("spazio massimo già raggiunto: niente registrazione")
    ex = None
    try:
        subprocess.run([*adb, "push", str(Path(__file__).with_name("tvambi-arm")), TV], check=True, stdout=subprocess.DEVNULL)
        ex = subprocess.Popen([*adb, "exec-out", f"chmod 755 {TV}; LD_LIBRARY_PATH=/vendor/lib:/system/lib exec {TV} --record {a.ogni} --fps {a.fps} "
                               f"--bridge-src {a.ingresso} --seconds {int(a.minuti * 60)} 2>/data/local/tmp/tvreg.log"], stdout=subprocess.PIPE)
        n = raccogli(ex.stdout, a.dir / datetime.datetime.now().strftime("%Y%m%d-%H%M%S"), a.max_gb * 1e9 - usati)
        print(f"fotogrammi piccoli {n[0]}, immagini intere {n[1]}, angoli {n[2]}")
    except KeyboardInterrupt: pass
    finally:
        if ex: ex.kill()
        subprocess.run([*adb, "shell", f"kill $(pidof tvreg) 2>/dev/null; cat {TV}.log; rm -f {TV} {TV}.log"])
if __name__ == "__main__": main()

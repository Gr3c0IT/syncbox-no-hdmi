#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Crea le animazioni illustrative dei README: python make.py  (servono cc, numpy, Pillow e il carattere Inter).

Non è una ripresa. Le scene sono disegnate qui; i 28 colori vengono dal codice vero della TV, tramite simulate.c.
Alone sul muro, box e stanza sono solo un disegno.
"""
import math, subprocess, sys, tempfile
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFont

QUI = Path(__file__).resolve().parent
TV = next(p for p in (QUI.parents[2] / "tv", QUI.parents[4] / "tv") if (p / "zones.h").exists())
W, H, SX, SY, SW, SH = 800, 500, 180, 78, 440, 248      # figura; schermo
FPS, PASSO = 60, 5                                      # motore a 60; si disegna un fotogramma su 5
SCENE = [(3.2, "mare", 0), (2.6, "citta", 0), (3.2, "strada", 1), (4.4, "strada", 2), (3.8, "film", 0)]
TESTI = {
    "en": ("SIMULATION", "drawn, not filmed", "No HDMI input:\nstrip cable only", "Console", ["28 zones follow the edges of the picture", "New scene, new colors",
           "Game effect: white stars, police lights", "Red stars: one slow red pulse every 4 seconds", "Movie with black bars: detected, then skipped"]),
    "it": ("SIMULAZIONE", "disegnata, non ripresa", "Niente HDMI:\nsolo cavo striscia", "Console", ["28 zone seguono i bordi dell'immagine", "Nuova scena, nuovi colori",
           "Effetto nei giochi: stelle bianche, luci della polizia", "Stelle rosse: un respiro rosso lento ogni 4 secondi", "Film con bande nere: riconosciute e saltate"]),
}
rng = np.random.default_rng(4)
FINESTRE = rng.random((60, 200)); ALTEZZE = .28 + .4 * rng.random(60); INSEGNE = rng.random((60, 3))


def misto(a, b, k):
    return np.asarray(a, float) * (1 - k[..., None]) + np.asarray(b, float) * k[..., None]


def scena(nome, t, w, h):
    """Immagine float 0-255; stesso disegno a ogni risoluzione."""
    y, x = np.mgrid[0:h, 0:w]; x = (x + .5) / w; y = (y + .5) / h
    if nome in ("mare", "film"):
        if nome == "film":                               # 2,39:1 dentro 16:9
            y0, y = y, (y - .128) / .744
        sole = .25 + .16 * t if nome == "mare" else .8 - .07 * t
        cielo = misto((40, 40, 150), (255, 120, 40), np.clip(y / .6, 0, 1)) if nome == "mare" else misto((10, 120, 130), (235, 200, 90), np.clip(y / .6, 0, 1))
        r = np.hypot((x - sole) * 1.78, y - .42)
        im = cielo + np.exp(-(r / .3) ** 2)[..., None] * np.array((190, 90, 10.))
        im[r < .085] = (255, 240, 180)
        onda = .5 + .5 * np.sin(y * 150 + np.sin(x * 9 + t * 2) * 2 - t * 5)
        mare = misto((150, 45, 90) if nome == "mare" else (20, 110, 90), (15, 30, 95) if nome == "mare" else (5, 35, 60), np.clip((y - .6) / .4, 0, 1))
        mare = mare + (np.exp(-((x - sole) / .1) ** 2) * onda)[..., None] * np.array((190, 130, 50.))
        im = np.where((y > .6)[..., None], mare, im)
        monte = .6 - .13 * np.abs(np.sin(x * 5 + 1)) - .05 * np.abs(np.sin(x * 13))
        im[(y > monte) & (y < .6) & (x > .55)] = (45, 20, 70) if nome == "mare" else (10, 45, 55)
        if nome == "film":
            im[(y0 < .128) | (y0 >= .872)] = 0
        return np.clip(im, 0, 255)
    if nome == "citta":
        p = x + t * .07; c = np.floor(p * 12).astype(int) % 60; q = (p * 12) % 1
        im = misto((60, 10, 110), (10, 120, 170), np.clip(y * 1.1, 0, 1))
        dentro = y > 1 - ALTEZZE[c]
        neon = np.stack([np.where(INSEGNE[c, 0] > .5, 255, 0), np.where(INSEGNE[c, 1] > .55, 210, 30), np.where(INSEGNE[c, 0] > .5, 120, 255)], -1).astype(float)
        im = np.where(dentro[..., None], neon * .22, im)
        fin = dentro & (q > .15) & (q < .85) & ((q * 6 % 1) > .4) & ((y * 24 % 1) > .45) & (FINESTRE[c, (np.floor(y * 24) * 7 + np.floor(q * 6)).astype(int) % 200] > .45)
        im = np.where(fin[..., None], neon, im)
        im = np.where((dentro & (y < 1 - ALTEZZE[c] + .02))[..., None], neon, im)
        return np.clip(im, 0, 255)
    # strada di notte, vista da dietro l'auto
    im = misto((12, 16, 40), (60, 50, 85), np.clip(y / .48, 0, 1))
    p = x + t * .02; c = np.floor(p * 16).astype(int) % 60
    alti = .48 - ALTEZZE[c] * .4
    im[y > alti] = (22, 24, 38)
    im[(y > alti) & (((p * 96) % 1) > .5) & (((y * 45) % 1) > .5) & (FINESTRE[c, np.floor(y * 45).astype(int) % 200] > .6)] = (200, 165, 90)
    prof = np.clip((y - .48) / .52, 1e-3, 1); largo = .04 + .62 * prof
    terra = y > .48
    im[terra] = (26, 40, 34)
    im[terra & (np.abs(x - .5) < largo)] = (48, 50, 58)
    fase = (1 / prof * .5 + t * 3) % 1
    im[terra & (np.abs(x - .5) < .012 * prof + .001) & (fase > .5)] = (225, 215, 170)
    im[terra & (np.abs(np.abs(x - .5) - largo) < .02 * prof)] = (190, 190, 200)
    dx = np.abs(x - .5 - .012 * math.sin(t * 2.2))
    im[(dx < .085) & (y > .7) & (y < .86)] = (30, 120, 130)
    im[(dx < .06 - (.7 - y) * .15) & (y > .62) & (y <= .7)] = (20, 50, 62)
    im[(dx < .085) & (dx > .055) & (y > .74) & (y < .78)] = (255, 60, 40)
    im[(dx < .078) & (dx > .05) & (y >= .86) & (y < .89)] = (8, 8, 10)
    return np.clip(im, 0, 255)


def stella(d, x, y, r, colore):
    d.polygon([(x + (r if k % 2 == 0 else r * .45) * math.sin(k * math.pi / 5), y - (r if k % 2 == 0 else r * .45) * math.cos(k * math.pi / 5)) for k in range(10)], fill=colore)


def main():
    quadri = []
    for i, (durata, nome, stato) in enumerate(SCENE):
        prima = 3.2 if stato == 2 else 0                 # la stessa strada prosegue
        quadri += [(i, nome, stato, prima + k / FPS) for k in range(round(durata * FPS))]
    dati = bytearray()
    for _, nome, stato, t in quadri:
        im = scena(nome, t, 256, 144).reshape(36, 4, 64, 4, 3).mean((1, 3))
        dati.append(stato); dati += np.dstack([im, np.full((36, 64), 255)]).astype(np.uint8).tobytes()
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run(["cc", "-O2", "-Wall", "-Wno-unused-function", "-I", str(TV), "-o", f"{tmp}/simula", str(QUI / "simulate.c"), "-lm"], check=True)
        led = np.frombuffer(subprocess.run([f"{tmp}/simula"], input=bytes(dati), capture_output=True, check=True).stdout, np.uint8).reshape(-1, 28, 3)
    assert len(led) == len(quadri)
    # l'ordine della striscia: 7 a sinistra dal basso, 14 sopra, 7 a destra dall'alto
    posti = [(SX, SY + SH * (6.5 - i) / 7) for i in range(7)] + [(SX + SW * (i + .5) / 14, SY) for i in range(14)] + [(SX + SW, SY + SH * (i + .5) / 7) for i in range(7)]
    yy, xx = np.mgrid[0:H, 0:W]
    alone = np.stack([1 / (1 + ((xx - a) ** 2 + (yy - b) ** 2) / 32 ** 2) ** 1.7 for a, b in posti], -1).astype(np.float32)
    muro = np.array((1., .97, .9), np.float32)
    F = lambda s, peso="Bold": ImageFont.truetype(f"/usr/share/fonts/opentype/inter/Inter-{peso}.otf", s)
    for lingua in sys.argv[1:] or TESTI:
        marchio, nota, senza, console, didascalie = TESTI[lingua]
        figure = []
        for k in range(0, len(quadri), PASSO):
            i, nome, stato, t = quadri[k]
            luce = (led[k] / 255.) ** 1.7                 # luminosità dell'alone scelta a occhio
            sfondo = (alone @ luce.astype(np.float32)) * muro
            sfondo = 1 - np.exp(-1.3 * sfondo) + np.array((.006, .006, .008))
            im = Image.fromarray((np.clip(sfondo, 0, 1) ** (1 / 2.2) * 255).astype(np.uint8)); d = ImageDraw.Draw(im)
            d.rectangle((0, 392, W, H), fill=(20, 19, 23)); d.rectangle((0, 392, W, 394), fill=(48, 45, 50))
            # cavi: console alla TV; box alla striscia
            d.line([(190, 372), (190, 345), (260, 345), (260, 320)], fill=(120, 125, 135), width=3)
            d.line([(590, 372), (590, 345), (560, 345), (560, 320)], fill=(120, 125, 135), width=3)
            d.rectangle((SX - 6, SY - 6, SX + SW + 5, SY + SH + 7), fill=(9, 9, 11))
            d.rectangle((370, SY + SH + 8, 430, 392), fill=(14, 14, 17)); d.rectangle((320, 386, 480, 392), fill=(14, 14, 17))
            im.paste(Image.fromarray(scena(nome, t, SW, SH).astype(np.uint8)), (SX, SY))
            if stato:
                for s in range(3):
                    stella(d, SX + SW - 20 - s * 24, SY + 20, 10, (240, 240, 235) if stato == 1 else (205, 45, 35))
            d.rounded_rectangle((150, 368, 232, 392), 4, fill=(52, 55, 64)); d.text((191, 380), console, font=F(13), fill=(235, 235, 240), anchor="mm")
            d.rounded_rectangle((548, 368, 642, 392), 4, fill=(235, 235, 238)); d.text((595, 380), "Sync Box", font=F(13), fill=(20, 20, 25), anchor="mm")
            d.multiline_text((652, 377), senza, font=F(12, "Medium"), fill=(225, 225, 230), anchor="lm", spacing=2)
            d.rounded_rectangle((12, 12, 158 if lingua == "en" else 172, 58), 6, fill=(255, 205, 40))
            d.text((21, 28), marchio, font=F(18), fill=(20, 20, 20), anchor="lm"); d.text((21, 47), nota, font=F(12, "Medium"), fill=(20, 20, 20), anchor="lm")
            d.text((W // 2, 446), didascalie[i], font=F(23), fill=(245, 245, 248), anchor="mm")
            figure.append(im)
        # kmax=1: ogni fotogramma intero, altrimenti sfumature e aloni lasciano tracce
        figure[0].save(QUI.parent / f"simulazione-{lingua}.webp", save_all=True, append_images=figure[1:], duration=1000 * PASSO // FPS, loop=0,
                       quality=80, method=2, kmin=0, kmax=1)


if __name__ == "__main__":
    main()

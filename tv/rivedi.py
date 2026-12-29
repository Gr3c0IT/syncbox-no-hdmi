#!/usr/bin/env python3
"""Ripassa una sessione di raccogli.py con lo stesso codice della TV (effetti.h) ed elenca gli effetti che sarebbero partiti,
con l'immagine grande più vicina da controllare, poi i salti di luce più grandi scartati e gli inseguimenti letti dalle stelle.
Per le stelle serve Pillow. Uso: rivedi.py raccolta/SESSIONE"""
import ctypes, gzip, subprocess, sys, tempfile
from pathlib import Path
from raccogli import leggi
QUI = Path(__file__).resolve().parent; NOMI = {1: "esplosione", 2: "lampo"}

def libreria(cartella):
    c, so = Path(cartella) / "fx.c", Path(cartella) / "fx.so"
    c.write_text("""#include "effetti.h"
#include "stelle.h"
static fx_t f; static uint8_t q[640*360*4];
void zero(int use){memset(&f,0,sizeof f);f.use=use;f.strength=.7f;}
static stars_t s; static uint8_t a[640*360*4];
void stelle_zero(void){memset(&s,0,sizeof s);}
static void rgba(const uint8_t*p){for(int i=0;i<640*360;i++)memcpy(a+i*4,p+i*3,3);}
int stelle(const uint8_t*p,int64_t t,int*n){rgba(p);int r=stars_track(&s,a,640,t);*n=s.count;return r;}
int leggi_stelle(const uint8_t*p,int*n,int*posti){rgba(p);for(int i=0;i<6;i++)posti[i]=star_slot(a,640,i);int k;return stars_read(a,640,n,&k);}
float su(void){return f.up;} float giu(void){return f.down;} int calda(void){return f.warm;} int media(int c){return (int)f.mean[c];}
void polizia(int v){f.police=v;}
int guarda(const uint8_t*p,int w,int h,int64_t t){for(int i=0;i<w*h;i++)memcpy(q+i*4,p+i*3,3);return fx_look(&f,q,w,h,t);}
void applica(uint8_t*o,int64_t t){layout_t l={7,14,7,0,CORNER_BL,0,12,{0,1,2}};rect_t z[MAX_ZONES];int n=build_zones(&l,64,36,z);fx_apply(&f,o,z,n,l.order,64,36,t);}
""")
    subprocess.run(["cc", "-O2", "-Wall", "-shared", "-Wno-unused-function", "-fPIC", f"-I{QUI}", "-o", str(so), str(c), "-lm"], check=True)
    l = ctypes.CDLL(str(so)); l.guarda.argtypes = [ctypes.c_char_p, ctypes.c_int, ctypes.c_int, ctypes.c_int64]
    l.applica.argtypes = [ctypes.c_char_p, ctypes.c_int64]
    l.stelle.argtypes = [ctypes.c_char_p, ctypes.c_int64, ctypes.POINTER(ctypes.c_int)]; l.su.restype = l.giu.restype = ctypes.c_float; return l

def inseguimenti(l, s, primo):
    try: from PIL import Image
    except ImportError: print("stelle: manca Pillow, salto"); return
    foto = sorted((int(f.name[:15]), f) for f in s.glob("*_angolo.*")); l.stelle_zero(); n = ctypes.c_int(); posti = (ctypes.c_int * 6)(); era = None; stati = {}
    nomi = "-BGR"; letto = ["nessuna", "debole", "sicura", "illeggibile"]
    for (us, f), (dopo, _) in zip(foto, foto[1:] + foto[-1:]):
        d = Image.open(f).convert("RGB").tobytes(); lettura = l.leggi_stelle(d, ctypes.byref(n), posti)
        chi = (letto[lettura], "".join(nomi[p] for p in posti)[::-1]); stati[chi] = stati.get(chi, 0) + 1
        for t in range(us, max(dopo, us + 1), 500000):  # le immagini uguali non sono state salvate: vale l'ultima
            on = l.stelle(d, t, ctypes.byref(n))
            if on != era: print(f"{(t - primo) / 6e7:7.2f} min  {['libero', 'INSEGUITO', 'lampeggianti', 'CERCATO'][on] + (f', stelle {n.value}' if on else ''):22}  {f.name}"); era = on
    print("letture (B bianca, G grigia, R rossa, da sinistra a destra):")
    for (come, p), k in sorted(stati.items(), key=lambda x: -x[1]): print(f"  {k:5}  {come:11}  {p}")

def main():
    s = Path(sys.argv[1]); foto = sorted((int(f.name[:15]), f.name) for f in s.glob("*_intera.*")); primo = n = 0; scarti = []; prima = None; tutto = buchi = 0
    with tempfile.TemporaryDirectory() as d, gzip.open(s / "piccole.gz") as z:
        l = libreria(d); l.zero(1); colore = lambda: "/".join(str(l.media(c)) for c in range(3))
        for _, w, h, us, rgb in leggi(z):
            primo = primo or us
            if prima: tutto += us - prima; buchi += (us - prima) * (us - prima > 100000)
            prima = us; e = l.guarda(rgb, w, h, us)
            if not e and l.su() >= .04: scarti.append((l.su(), l.giu(), l.calda(), us, colore()))
            if e:
                n += 1; vicina = min(foto, key=lambda f: abs(f[0] - us), default=(0, "-"))[1]
                print(f"{(us - primo) / 6e7:7.2f} min  {NOMI[e]:10}  {l.su():4.0%} {l.giu():4.0%}  RGB {colore():11}  {vicina}")
        if tutto and buchi > tutto * .1: print(f"ATTENZIONE: buchi per il {buchi / tutto:.0%} del tempo, il risultato su esplosioni e lampi non vale")
        print(f"{n} effetti\nsalti di luce scartati più grandi (schiarito, scurito):"); presi = []
        for su, giu, calda, us, rgb in sorted(scarti, reverse=True):
            if len(presi) == 15: break
            if all(abs(us - p) > 2000000 for p in presi):
                presi.append(us); vicina = min(foto, key=lambda f: abs(f[0] - us), default=(0, "-"))[1]
                print(f"{(us - primo) / 6e7:7.2f} min  {su:4.0%} {giu:4.0%} {'caldo ' if calda else 'freddo'}  RGB {rgb:11}  {vicina}")
        inseguimenti(l, s, primo)
if __name__ == "__main__": main()

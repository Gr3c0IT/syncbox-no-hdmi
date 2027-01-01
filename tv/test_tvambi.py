#!/usr/bin/env python3
"""Prove sul PC: compila tvambi, lo fa inviare a un socket locale e controlla zone, verso, colori e chiusura."""
import http.server, json, signal, socket, subprocess, sys, tempfile, threading, time, unittest
from pathlib import Path
QUI = Path(__file__).resolve().parent
TMP = tempfile.TemporaryDirectory(); EXE = TMP.name + "/tvambi"

def setUpModule():
    subprocess.run(["cc", "-O1", "-g", "-Wall", "-Wextra", "-Werror", "-fsanitize=address,undefined", "-o", EXE, str(QUI / "tvambi.c"), "-ldl", "-lpthread", "-lm"], check=True)

class Prova(unittest.TestCase):
    def setUp(self):
        self.s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); self.s.bind(("127.0.0.1", 0)); self.s.settimeout(3)
        self.port = str(self.s.getsockname()[1]); self.addCleanup(self.s.close)
    def avvia(self, *arg, **kw):
        p = subprocess.Popen([EXE, "--host", "127.0.0.1", "--port", self.port, *arg], stderr=subprocess.PIPE, text=True, **kw)
        self.addCleanup(lambda: (p.poll() is None and p.kill(), p.wait(), p.stderr.close(), p.stdin and p.stdin.close()))
        return p
    def lati(self, *arg, order="BRG"):
        p = self.avvia("--pattern", "sides", *arg)
        d = self.s.recv(4096); p.terminate(); self.assertEqual(p.wait(5), 0)
        self.s.setblocking(False)  # scarta la coda: i pacchetti rimasti sono del vecchio orientamento
        try:
            while True: self.s.recv(4096)
        except BlockingIOError: pass
        self.s.settimeout(3)
        pos = [order.index(c) for c in "RGB"]
        nomi = {(255, 0, 0): "S", (0, 255, 0): "A", (0, 0, 255): "D", (255, 255, 255): "B"}
        return "".join(nomi.get(tuple(d[i + k] for k in pos), "?") for i in range(0, len(d), 3)), d
    def test_predefinito_28_zone_brg(self):
        z, d = self.lati(); self.assertEqual(len(d), 84); self.assertEqual(d[:3], bytes([0, 255, 0]))
        self.assertEqual(z[:7] + z[21:], "S" * 7 + "D" * 7); self.assertEqual(set(z[11:17]), {"A"})
    def test_ordine_colore(self): self.assertEqual(self.lati("--order", "RGB", order="RGB")[1][:3], bytes([255, 0, 0]))
    def test_antiorario_da_destra(self):
        z, _ = self.lati("--corner", "br", "--dir", "ccw"); self.assertEqual(z[:7] + z[21:], "D" * 7 + "S" * 7)
    def test_tutti_gli_angoli_e_versi(self):
        attesi = {("bl", "cw"): "SADB", ("tl", "cw"): "ADBS", ("tr", "cw"): "DBSA", ("br", "cw"): "BSAD",
                  ("bl", "ccw"): "BDAS", ("tl", "ccw"): "SBDA", ("tr", "ccw"): "ASBD", ("br", "ccw"): "DASB"}
        for (c, r), v in attesi.items():
            with self.subTest(c=c, r=r): self.assertEqual(self._lato_centro(c, r), v)
    def _lato_centro(self, c, r):
        z, _ = self.lati("--zones", "3,3,3,3", "--corner", c, "--dir", r); return "".join(z[i] for i in (1, 4, 7, 10))
    def test_scorrimento_una_zona_per_volta(self):
        p = self.avvia("--pattern", "run", "--fps", "60", "--seconds", "3"); visti = []
        while True:
            self.s.settimeout(1)
            try: d = self.s.recv(4096)
            except socket.timeout: break
            m = [i for i in range(28) if sum(d[i * 3:i * 3 + 3]) == 765]
            if not visti or visti[-1] != m: visti.append(m)
        # agli angoli due zone si sovrappongono, quindi possono risultare piene insieme
        self.assertGreaterEqual(len(visti), 28)
        for i in range(28): self.assertIn(i, visti[i]); self.assertLessEqual(len(visti[i]), 2)
        self.assertEqual(p.wait(5), 0)
    def test_cadenza_60(self):
        self.avvia("--pattern", "sides"); self.s.recv(4096); t = time.monotonic(); n = 0
        while time.monotonic() - t < 3: self.s.recv(4096); n += 1
        self.assertAlmostEqual(n / 3, 60, delta=2)
    def test_chiusura_pulita(self):
        for sig in (signal.SIGTERM, signal.SIGINT, signal.SIGHUP):
            p = self.avvia("--pattern", "sides"); self.s.recv(4096); p.send_signal(sig); self.assertEqual(p.wait(3), 0)
    def test_si_ferma_se_chi_lo_avvia_sparisce(self):
        p = self.avvia("--pattern", "sides", "--stdin-watch", stdin=subprocess.PIPE); self.s.recv(4096)
        self.assertIsNone(p.poll()); p.stdin.close(); self.assertEqual(p.wait(3), 0); p.stdin = None
    def _file(self, testo):
        f = Path(TMP.name) / "m.json"; f.write_text(testo); return str(f)
    def test_mappa_da_file(self):
        z, d = self.lati("--map", self._file(json.dumps({"rev": "a", "zones": 3, "points": [[1, .5], [.5, 0], [0, .5]]}))); self.assertEqual((z, len(d)), ("DAS", 9))
    def test_mappa_stimata_del_tcl(self):
        z, d = self.lati("--map", str(QUI / "zone-map.json")); self.assertEqual(len(d), 84); self.assertEqual((z[2:8], z[20:26]), ("D" * 6, "S" * 6)); self.assertEqual(set(z[12:16]), {"A"})
    def test_mappa_da_155_zone(self):
        p = [[1, 1 - i / 39] for i in range(40)] + [[1 - i / 75, 0] for i in range(75)] + [[0, i / 39] for i in range(40)]
        z, d = self.lati("--map", self._file(json.dumps({"zones": 155, "points": p}))); self.assertEqual(len(d), 465); self.assertEqual((z[:30], z[-30:]), ("D" * 30, "S" * 30))
    def test_mappe_sbagliate(self):
        for t in ("", "{}", '{"zones":28}', '{"points":[]}', '{"points":[[0,0],[1.2,0]]}', '{"points":[[0,0],[1', '{"points":[[nan,0]]}', '{"points":[' + ",".join(["[0,0]"] * 401) + "]}"):
            with self.subTest(t=t[:30]): self.assertEqual(self.avvia("--pattern", "sides", "--map", self._file(t)).wait(3), 2)
    def test_mappa_dalla_box(self):
        q = lambda *p: json.dumps({"rev": "x", "zones": len(p), "points": p}).encode(); S, D, A = [0, .5], [1, .5], [.5, 0]
        st = {"/map/rev": None, "/map.json": None}; letture = []
        class H(http.server.BaseHTTPRequestHandler):
            def do_GET(s):
                letture.append(s.path); b = st.get(s.path); s.send_response(404 if b is None else 200); s.end_headers(); s.wfile.write(b or b"no")
            def log_message(s, *a): pass
        srv = http.server.HTTPServer(("127.0.0.1", 0), H); threading.Thread(target=srv.serve_forever, daemon=True).start()
        self.addCleanup(srv.server_close); self.addCleanup(srv.shutdown)
        self.avvia("--pattern", "sides", "--map", self._file(q(D, S).decode()), "--map-box", "--map-every", "1", "--map-port", str(srv.server_port))
        nomi = {b"\0\xff\0": "S", b"\xff\0\0": "D", b"\0\0\xff": "A"}
        def dopo(s=1.6):
            fine = time.monotonic() + s
            while time.monotonic() < fine: d = self.s.recv(4096)
            return "".join(nomi.get(d[i:i + 3], "?") for i in range(0, len(d), 3))
        self.assertEqual(dopo(), "DS")                                                   # 404: resta il file
        st.update({"/map/rev": b"r1", "/map.json": b"rotta"}); self.assertEqual(dopo(), "DS")
        st["/map.json"] = q(S, D); self.assertEqual(dopo(), "SD")                        # riprova la stessa revisione
        n = letture.count("/map.json"); self.assertEqual(dopo(), "SD"); self.assertEqual(letture.count("/map.json"), n)
        st.update({"/map/rev": b"r2\n", "/map.json": q(S, A, D)}); self.assertEqual(dopo(), "SAD")   # cambia anche il numero di zone
        st.update({"/map/rev": None}); self.assertEqual(dopo(), "SAD")
    def test_ponte_fire_stick(self):
        info = Path(TMP.name) / "HDMI_INFO"; info.write_text("---\nActiveSrc(UI)                  12 (10:HDMI1)\n")
        u = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); u.bind(("127.0.0.1", 0)); porta = u.getsockname()[1]; u.close()
        self.avvia("--pattern", "protetta", "--map", str(QUI / "zone-map.json"), "--bridge-port", str(porta), "--bridge-info", str(info))
        inv = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); self.addCleanup(inv.close); W, H = 32, 15
        img = bytes(v for y in range(H) for x in range(W) for v in ((255, 0, 0) if x < 8 else (0, 0, 255) if x >= 24 else (0, 255, 0)))
        def prova(p, s):
            self.s.setblocking(False)
            try:
                while True: self.s.recv(4096)
            except BlockingIOError: pass
            self.s.settimeout(.05); n = 0; d = b""; fine = time.monotonic() + s
            while time.monotonic() < fine:
                if p: inv.sendto(p, ("127.0.0.1", porta))
                try: d = self.s.recv(4096); n += 1
                except TimeoutError: pass
            return n, d
        testa = b"FAM1" + bytes([W, H, 0, 0]); time.sleep(.3)
        for rotto in (b"", testa, testa + img[:-1], testa + img + b"x", b"FAM2" + testa[4:] + img, b"FAM1" + bytes([255, 255, 0, 0]) + img):
            with self.subTest(l=len(rotto)): self.assertEqual(prova(rotto, .3)[0], 0)
        n, d = prova(testa + img, 1.5); self.assertGreater(n, 60); self.assertEqual(len(d), 84)
        self.assertEqual((d[4 * 3:4 * 3 + 3], d[14 * 3:14 * 3 + 3], d[23 * 3:23 * 3 + 3]), (b"\xff\0\0", b"\0\0\xff", b"\0\xff\0"))   # BRG: blu a destra, verde in alto, rosso a sinistra
        info.write_text("ActiveSrc(UI)                  10 (10:HDMI1)\n"); prova(testa + img, .7); self.assertEqual(prova(testa + img, .5)[0], 0)   # altro ingresso
        info.write_text("ActiveSrc(UI)                  12 (10:HDMI1)\n"); self.assertGreater(prova(testa + img, 1)[0], 10)
        prova(None, 1.2); self.assertEqual(prova(None, .6)[0], 0)   # app ferma: smette entro circa 1 s
    def test_film_con_bande(self):
        self.avvia("--pattern", "film", "--map", str(QUI / "zone-map.json"), "--bars"); self.s.recv(999); fine = time.monotonic() + 1.6
        while time.monotonic() < fine: d = self.s.recv(999)
        self.assertEqual((d[0:3], d[14 * 3:14 * 3 + 3]), (b"\xff\0\0", b"\0\0\xff"))   # basso a destra blu, alto verde: niente nero
    def test_opzioni_sbagliate(self):
        for a in (["--order", "RRG"], ["--zones", "7,14"], ["--zones", "0,0,0,0"], ["--corner", "xx"], ["--fps", "120"], ["--dir", "su"], ["--size", "63x36"]):
            with self.subTest(a=a): self.assertEqual(self.avvia("--pattern", "sides", *a).wait(3), 2)

W, H = 128, 72
def quadro(alto=0, basso=0, sx=0, dx=0, v=120, extra=(), fondo=0):
    """Immagine grigia con bande nere; extra: rettangoli (x0, y0, x1, y1) chiari, come i sottotitoli."""
    b = bytearray(bytes([fondo, fondo, fondo, 255]) * (W * H))
    for x0, y0, x1, y1 in ((sx, alto, W - dx, H - basso), *extra):
        for y in range(y0, y1): b[(y * W + x0) * 4:(y * W + x1) * 4] = bytes([v, v, v, 255]) * (x1 - x0)
    return bytes(b)

LOGHI = [(1, 0, 5, 3), (7, 5, 24, 8), (119, 64, 124, 66)]
class Bande(unittest.TestCase):
    """Stesse sequenze per la versione C (TV) e quella Java (Fire Stick): devono dare gli stessi tagli."""
    CASI = {  # nome: ([(quadro, secondi)], taglio verticale e orizzontale attesi alla fine)
        "pieno": ([(quadro(), 3)], (0, 0)),
        "2.39:1": ([(quadro(9, 9), 2)], (10, 0)),
        "2.39:1 appena iniziato": ([(quadro(9, 9), .5)], (0, 0)),
        "4:3": ([(quadro(sx=16, dx=16), 2)], (0, 17)),
        "sottotitoli nella banda": ([(quadro(9, 9), 2), (quadro(9, 9, extra=[(40, 65, 90, 69)]), 5)], (10, 0)),
        "sottotitoli dall'inizio": ([(quadro(9, 9, extra=[(40, 65, 90, 69)]), 3), (quadro(9, 9), 2)], (10, 0)),
        "nero tra le scene": ([(quadro(9, 9), 2), (quadro(v=0), 3)], (10, 0)),
        "torna a tutto schermo": ([(quadro(9, 9), 2), (quadro(), .4)], (0, 0)),
        "scena quasi buia": ([(quadro(30, 30, 50, 50), 3)], (0, 0)),
        "buio solo in alto": ([(quadro(9, 0), 3)], (0, 0)),
        # posizioni misurate in Smarters sulla Fire Stick: simbolo e scritta in alto a sinistra, simbolo in basso a destra
        "loghi nelle bande": ([(quadro(9, 9, extra=LOGHI), 5)], (10, 0)),
        "loghi, appena iniziato": ([(quadro(9, 9, extra=LOGHI), .5)], (0, 0)),
        # Rakuten TV sul TCL: bande grigio scuro, che cambiano livello, e scene buie
        "bande grigie": ([(quadro(9, 9, fondo=32), 2)], (10, 0)),
        "grigio che cambia": ([(quadro(9, 9, fondo=17), 2), (quadro(9, 9, fondo=47), 2), (quadro(9, 9), 2)], (10, 0)),
        "scena buia a taglio fatto": ([(quadro(9, 9), 2), (quadro(14, 14, v=60), 15), (quadro(9, 9), 1)], (10, 0)),
        "scena buia, poi chiara": ([(quadro(14, 14, 20, 20, v=60), 15), (quadro(9, 9), 2)], (10, 0)),
        "dissolvenza al grigio": ([(quadro(9, 9), 2), (quadro(v=30), 3)], (10, 0)),
        "tutto schermo buio": ([(quadro(v=22), 10)], (0, 0)),
        "loghi e sottotitoli": ([(quadro(9, 9, extra=LOGHI), 5), (quadro(9, 9, extra=LOGHI + [(40, 65, 90, 69)]), 5)], (10, 0)),
        "loghi, poi tutto schermo": ([(quadro(9, 9, extra=LOGHI), 5), (quadro(), .4)], (0, 0)),
        "4:3 con logo nella banda": ([(quadro(sx=16, dx=16, extra=[(4, 5, 12, 11)]), 5)], (0, 17)),
        "bordo sfumato di una riga": ([(quadro(9, 9), 2), (quadro(8, 9), 4)], (10, 0)),
    }
    def test_c(self):
        import ctypes
        c = Path(TMP.name) / "b.c"; so = Path(TMP.name) / "b.so"
        c.write_text('#include "bars.h"\n#include <string.h>\nstatic bars_t s;void zero(void){memset(&s,0,sizeof s);}\nvoid f(const uint8_t*p,int w,int h,int64_t t,int*o){bars_track(&s,p,w,h,t);o[0]=bar_cut(&s.v);o[1]=bar_cut(&s.h);}\n')
        subprocess.run(["cc", "-O1", "-shared", "-fPIC", f"-I{QUI}", "-o", str(so), str(c)], check=True); lib = ctypes.CDLL(str(so)); o = (ctypes.c_int * 2)()
        for nome, (fasi, atteso) in self.CASI.items():
            lib.zero(); t = 1000000
            for q, s in fasi:
                for _ in range(int(s * 30)): lib.f(q, W, H, ctypes.c_int64(t), o); t += 33333
            with self.subTest(nome): self.assertEqual(tuple(o), atteso)
    @unittest.skipUnless(__import__("shutil").which("javac"), "manca javac")
    def test_java(self):
        d = Path(TMP.name) / "j"; d.mkdir()
        (d / "T.java").write_text("""package tv.fam.stick; import java.nio.*; import java.nio.file.*;
public class T { public static void main(String[] a) throws Exception { for (int i = 0; i < a.length; ) { Bars b = new Bars(); long t = 1000; int n = Integer.parseInt(a[i++]);
 for (int k = 0; k < n; k++) { ByteBuffer p = ByteBuffer.wrap(Files.readAllBytes(Paths.get(a[i++]))); int c = Integer.parseInt(a[i++]); for (int j = 0; j < c; j++) { b.track(p, 128, 72, 4, 512, t); t += 33; } }
 System.out.println(b.cutV() + " " + b.cutH()); } } }""")
        subprocess.run(["javac", "-d", str(d), str(d / "T.java"), str(QUI / "firestick/src/tv/fam/stick/Bars.java")], check=True); arg = []
        for i, (fasi, _) in enumerate(self.CASI.values()):
            arg.append(str(len(fasi)))
            for k, (q, s) in enumerate(fasi): f = d / f"{i}_{k}"; f.write_bytes(q); arg += [str(f), str(int(s * 30.4))]
        out = subprocess.run(["java", "-cp", str(d), "tv.fam.stick.T", *arg], check=True, capture_output=True, text=True).stdout.split("\n")
        for nome, (_, atteso), riga in zip(self.CASI, self.CASI.values(), out):
            with self.subTest(nome): self.assertEqual(tuple(map(int, riga.split())), atteso)

class Ombre(unittest.TestCase):
    """Schiarimento delle ombre, provato direttamente su zones.h."""
    @classmethod
    def setUpClass(cls):
        import ctypes
        c = Path(TMP.name) / "z.c"; so = Path(TMP.name) / "z.so"
        c.write_text('#include "zones.h"\nvoid f(const uint8_t *p, float g, float b, uint8_t *o){rect_t z={0,0,1,1};int r[3]={0,1,2};sample_zones(p,1,&z,1,r,g,b,o);}\n')
        subprocess.run(["cc", "-shared", "-fPIC", f"-I{QUI}", "-o", str(so), str(c), "-lm"], check=True)
        cls.lib = ctypes.CDLL(str(so)); cls.ct = ctypes
        cls.lib.f.argtypes = [ctypes.c_char_p, ctypes.c_float, ctypes.c_float, ctypes.c_char_p]
    def z(self, rgb, g=.5, b=2.):
        o = self.ct.create_string_buffer(3); self.lib.f(bytes([*rgb, 255]), g, b, o); return tuple(o.raw)
    def test_spento_non_cambia_nulla(self):
        for c in ((0, 0, 0), (1, 2, 3), (16, 90, 200), (255, 255, 255)): self.assertEqual(self.z(c, 1.), c)
    def test_nero_e_bianco(self):
        self.assertEqual((self.z((0, 0, 0)), self.z((2, 1, 2)), self.z((255, 255, 255))), ((0,) * 3, (0,) * 3, (255,) * 3))
    def test_ombre_piu_chiare_e_curva_crescente(self):
        v = [self.z((i, i, i))[0] for i in range(256)]; self.assertEqual(v, sorted(v)); self.assertEqual((v[16], v[64]), (64, 128)); self.assertTrue(all(v[i] >= i for i in range(6, 256)))
    def test_tinta_invariata(self):
        for c in ((40, 20, 10), (8, 16, 32), (200, 100, 50)):
            o = self.z(c); k = max(o) / max(c)
            for a, b in zip(c, o): self.assertAlmostEqual(a * k, b, delta=2)
@unittest.skipUnless(__import__("shutil").which("javac"), "manca javac")
class GammaApp(unittest.TestCase):
    """Regolazione delle scene scure nelle due app, sul codice Java vero."""
    def java(self, nome, sorgente, corpo, *arg):
        d = Path(TMP.name) / nome; d.mkdir(exist_ok=True); pacchetto = "tcl" if "tcl" in sorgente else "stick"
        (d / "T.java").write_text(f"package tv.fam.{pacchetto}; import java.nio.*; public class T {{ public static void main(String[] a) throws Exception {{ {corpo} }} }}")
        subprocess.run(["javac", "-d", str(d), str(d / "T.java"), str(QUI / sorgente)], check=True, stderr=subprocess.DEVNULL)
        return subprocess.run(["java", "-cp", str(d), f"tv.fam.{pacchetto}.T", *arg], check=True, capture_output=True, text=True).stdout.split()
    def test_fire_stick(self):
        # una riga per gamma e livello: colore (v, v/2, v/4) su tutta la griglia, un pixel per cella
        out = self.java("grid", "firestick/src/tv/fam/stick/Grid.java", """for (int s = -4; s <= 4; s++) for (int v = 0; v < 256; v++) {
 byte[] p = new byte[32 * 15 * 4], o = Grid.newPacket(); for (int i = 0; i < p.length; i += 4) { p[i] = (byte) v; p[i + 1] = (byte) (v / 2); p[i + 2] = (byte) (v / 4); }
 Grid.fill(ByteBuffer.wrap(p), 32, 15, 4, 128, 0, 0, 0, Grid.gains(1 - s / 10f), o); System.out.println((o[8] & 255) + "," + (o[9] & 255) + "," + (o[10] & 255)); }""")
        v = [tuple(map(int, r.split(","))) for r in out]; self.assertEqual(len(v), 9 * 256); t = {s: v[(s + 4) * 256:(s + 5) * 256] for s in range(-4, 5)}
        self.assertEqual(t[0], [(i, i // 2, i // 4) for i in range(256)])   # 0 = identico a prima
        for s, r in t.items():
            top = [x[0] for x in r]
            with self.subTest(s): self.assertEqual((top[:3] if s >= 0 else [0, 1, 2], top[255]), ([0, 1, 2], 255)); self.assertEqual(top, sorted(top))
            for i in range(40, 256): self.assertAlmostEqual(r[i][1] / r[i][0], (i // 2) / i, delta=.04)
            if s < 4: self.assertTrue(all(a[0] <= b[0] for a, b in zip(r, t[s + 1])))
        self.assertAlmostEqual(t[4][32][0], 255 * (32 / 255) ** .6, delta=1); self.assertAlmostEqual(t[-4][32][0], 255 * (32 / 255) ** 1.4, delta=1)
    def test_tcl_e_box(self):
        st = {"g": .5, "rotta": False}; visti = []
        class H(http.server.BaseHTTPRequestHandler):
            def r(s, c, b=b""): s.send_response(c); s.send_header("Content-Length", str(len(b))); s.end_headers(); s.wfile.write(b)
            def do_GET(s): s.r(200, b"{}" if st["rotta"] else b'{"rev":"0a","gamma":%.2f,"lampi":false,"polizia":false,"intensita":70}' % st["g"]) if s.path == "/tv.json" else s.r(404)
            def do_POST(s):
                visti.append((s.path, s.headers["Content-Length"])); u, q = s.path.split("?value=")
                if u != "/number/TV%3A%20shadow%20curve/set": return s.r(404)
                st["g"] = float(q); s.r(200)
            def log_message(s, *a): pass
        srv = http.server.HTTPServer(("127.0.0.1", 0), H); threading.Thread(target=srv.serve_forever, daemon=True).start()
        self.addCleanup(srv.server_close); self.addCleanup(srv.shutdown)
        def cambia(*passi): return self.java("tcl", "tcl/src/tv/fam/tcl/Shadows.java", 'for (int i = 1; i < a.length; i++) try { System.out.println(Shadows.change("http://127.0.0.1:" + a[0], Integer.parseInt(a[i]))); } catch (java.io.IOException e) { System.out.println("errore"); }', str(srv.server_port), *map(str, passi))
        self.assertEqual(cambia(0), ["50"]); self.assertEqual(visti, [])                      # leggere non scrive
        self.assertEqual(cambia(-5, -5, 5), ["45", "40", "45"]); self.assertEqual((st["g"], visti[-1][1]), (.45, "0"))
        st["g"] = .3; n = len(visti); self.assertEqual(cambia(-5), ["30"]); self.assertEqual(len(visti), n)   # ai limiti non scrive
        st["g"] = 1; self.assertEqual(cambia(5, -5), ["100", "95"])
        st["rotta"] = True; self.assertEqual(cambia(-5), ["errore"]); self.assertEqual(st["g"], .95)
if __name__ == "__main__": unittest.main()

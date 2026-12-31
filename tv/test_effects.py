#!/usr/bin/env python3
"""Prove sul PC degli effetti per i giochi, con immagini simulate, e della raccolta."""
import http.server, io, random, re, socket, subprocess, tempfile, threading, time, unittest
from pathlib import Path
import record as raccogli, replay as rivedi
QUI = Path(__file__).resolve().parent; TMP = tempfile.TemporaryDirectory(); W, H = 64, 36; FPS = 16667
def setUpModule():
    global L; L = rivedi.libreria(TMP.name)
    subprocess.run(["cc", "-O1", "-g", "-Wall", "-Wextra", "-Werror", "-fsanitize=address,undefined", "-o", TMP.name + "/tvambi", str(QUI / "tvambi.c"), "-ldl", "-lpthread", "-lm"], check=True)

def scena(seme=1, sposta=0, luce=1., macchia=None):
    """Città notturna a blocchi; macchia: (cx, cy, raggio, colore) aggiunta sopra."""
    r = random.Random(seme); blocchi = [[[r.randrange(15, 110) for _ in range(3)] for _ in range(40)] for _ in range(9)]; b = bytearray()
    for y in range(H):
        for x in range(W):
            c = [min(255, int(v * luce)) for v in blocchi[y // 4][(x + sposta) // 4 % 40]]
            if macchia and (x - macchia[0]) ** 2 + (y - macchia[1]) ** 2 < macchia[2] ** 2: c = [max(a, m) for a, m in zip(c, macchia[3])]
            b += bytes(c)
    return bytes(b)
FUOCO = (255, 150, 40)

class Impulsi(unittest.TestCase):
    def esiti(self, quadri, uso=1):
        L.zero(uso); return [(i, e) for i, q in enumerate(quadri) if (e := L.guarda(q, W, H, 1000000 + i * FPS))]
    def test_esplosione_entro_tre_fotogrammi(self):
        q = [scena()] * 30 + [scena(macchia=(30, 20, r, FUOCO)) for r in (4, 9, 14, 16, 16, 14, 10, 6)] + [scena()] * 20
        e = self.esiti(q); self.assertEqual([t for _, t in e], [1]); self.assertLessEqual(e[0][0], 33)
    def test_fotogramma_sbagliato_isolato(self):
        for sbagliato in (scena(macchia=(30, 20, 18, FUOCO)), scena(7, luce=2.4, macchia=(0, 0, 40, FUOCO)), bytes([250] * (W * H * 3))):
            self.assertEqual(self.esiti([scena()] * 30 + [sbagliato] + [scena()] * 30 + [sbagliato] + [scena()] * 5), [])
    def test_soglie_sui_casi_visti_nei_video(self):
        # parte di schermo (in righe) e colore medio della parte schiarita, misurati il 28/12/2026
        for righe, rgb, atteso in ((16, (210, 168, 129), [1]), (5, (165, 127, 96), []), (5, (177, 150, 131), []), (27, (149, 60, 72), []), (15, (9, 59, 195), []), (27, (158, 149, 150), []), (16, (160, 138, 121), [])):
            with self.subTest(rgb=rgb): self.assertEqual([t for _, t in self.esiti([bytes([40] * (W * H * 3))] * 40 + [bytes(rgb) * (W * righe) + bytes([40] * (W * (H - righe) * 3))] * 10)], atteso)
    def test_lampo(self):
        q = [scena(luce=.5)] * 30 + [bytes(min(255, v + 200) for v in scena(luce=.5))] * 4 + [scena(luce=.5)] * 30
        self.assertEqual([t for _, t in self.esiti(q)], [2])
    def test_niente_su_scena_ferma_e_camera(self):
        self.assertEqual(self.esiti([scena()] * 60), []); self.assertEqual(self.esiti([scena(sposta=i // 2) for i in range(120)]), [])
        self.assertEqual(self.esiti([scena(sposta=i * 2, luce=2.2) for i in range(90)]), [])
    def test_niente_su_cambi_di_inquadratura(self):
        for s in range(2, 14):
            with self.subTest(s): self.assertEqual(self.esiti([scena(1, luce=2)] * 20 + [scena(s, luce=2)] * 20), [])
    def test_niente_dopo_schermo_nero(self): self.assertEqual(self.esiti([bytes(W * H * 3)] * 30 + [scena(luce=2.2)] * 20), [])
    def test_niente_per_insegna_o_fari(self): self.assertEqual(self.esiti([scena()] * 30 + [scena(macchia=(30, 30, 7, (255, 255, 250)))] * 20), [])
    def test_alba_graduale(self): self.assertEqual(self.esiti([scena(luce=.5 + i / 100) for i in range(200)]), [])
    def test_mai_piu_di_uno_al_secondo(self):
        q = [scena(macchia=(30, 20, 15, FUOCO)) if i // 5 % 2 else scena() for i in range(300)]; t = [i for i, _ in self.esiti(q)]
        self.assertGreaterEqual(len(t), 2); self.assertGreaterEqual(min(b - a for a, b in zip(t, t[1:])) * FPS, 1000000)
    def test_spenti(self): self.assertEqual(self.esiti([scena()] * 30 + [scena(macchia=(30, 20, 15, FUOCO))] * 5, 0), [])

class Stelle(unittest.TestCase):
    """Angolo 640x360 ricostruito dalle misure prese sulla TV, con forma delle stelle presunta."""
    BIANCA, GRIGIA, ROSSA = (182, 182, 180), (108, 108, 107), (102, 33, 25)
    def angolo(self, stelle=(), icone=0, sfondo=(70, 90, 120), rumore=12, seme=1):
        from PIL import Image, ImageDraw; import math
        r = random.Random(seme); im = Image.new("RGB", (32, 18)); im.putdata([tuple(max(0, min(255, c + r.randint(-rumore, rumore))) for c in sfondo) for _ in range(576)])
        im = im.resize((640, 360), Image.BICUBIC); d = ImageDraw.Draw(im)
        for i, c in enumerate(stelle):
            x = 593 - 36 * i; d.polygon([(x + (15 if k % 2 == 0 else 7) * math.sin(k * math.pi / 5), 45 - (15 if k % 2 == 0 else 7) * math.cos(k * math.pi / 5)) for k in range(10)], fill=c)
        if icone:
            for x in (595, 561, 527)[:icone]: d.ellipse((x - 14, 66, x + 14, 94), fill=(105, 35, 28)); d.rectangle((x - 4, 76, x + 4, 84), fill=(230, 230, 230))
        return im.tobytes()
    def leggi(self, d):
        import ctypes; n = ctypes.c_int(); p = (ctypes.c_int * 6)(); return L.leggi_stelle(d, ctypes.byref(n), p), n.value
    def corri(self, quadri):
        import ctypes; L.stelle_zero(); n = ctypes.c_int(); t = 1000000; o = []
        for d, s in quadri: o.append(L.stelle(d, t, ctypes.byref(n))); t += int(s * 1e6)
        return o
    def segui(self, fasi): return self.corri([(d, .5) for d, s in fasi for _ in range(int(s * 2))])
    def test_conta_su_sfondi_diversi(self):
        for sf in ((10, 12, 15), (70, 90, 120), (120, 118, 110)):
            for n in range(1, 7):
                with self.subTest(sf=sf, n=n): self.assertEqual(self.leggi(self.angolo([self.BIANCA] * n, sfondo=sf)), (2, n))
    def test_rosse_e_icone(self):
        self.assertEqual(self.leggi(self.angolo([self.ROSSA] * 2)), (2, 2)); self.assertEqual(self.leggi(self.angolo([self.ROSSA]))[0], 1); self.assertEqual(self.leggi(self.angolo([(18, 18, 20)] * 2, icone=3))[0], 2)
        for k in (2, 3): self.assertEqual(self.leggi(self.angolo([self.GRIGIA], icone=k)), (2, 1)); self.assertEqual(self.leggi(self.angolo([self.BIANCA] * 4, icone=k)), (2, 4))
        self.assertNotEqual(self.leggi(self.angolo(icone=1))[0], 2)
    def test_prima_stella_illeggibile(self): self.assertEqual(self.leggi(self.angolo([(255, 200, 120)] + [self.BIANCA] * 3)), (2, 4))
    def test_niente_su_sfondi_senza_stelle(self):
        for sf in ((0, 0, 0), (28, 30, 43), (105, 35, 28), (182, 182, 180), (255, 255, 255), (108, 108, 107), (200, 90, 40)):
            for r in (0, 12, 60):
                for s in range(8):
                    with self.subTest(sf=sf, r=r, s=s): self.assertNotEqual(self.leggi(self.angolo(sfondo=sf, rumore=r, seme=s))[0], 2)
    def letture(self, stelle, periodo=0, s=6, buio=False, passo=(.3, .4)):
        """Coppie (tempo, stato) su stelle fisse o lampeggianti bianco/grigio."""
        sf = (12, 12, 14) if buio else (40, 42, 45); a = self.angolo([self.BIANCA] * stelle, sfondo=sf); b = self.angolo([(18, 18, 20) if buio else self.GRIGIA] * stelle, sfondo=sf); o = []; t = 0; k = 0
        while t < s: o.append((b if periodo and t % periodo >= periodo / 2 else a, passo[k % 2])); t += passo[k % 2]; k += 1
        return o
    def test_inseguito_cercato_lampeggio_libero(self):
        R = [(self.angolo([self.ROSSA] * 2, sfondo=(40, 42, 45)), .5)]; V = [(self.angolo(), .5)]
        o = self.corri(self.letture(2)); self.assertEqual(o[1:], [1] * (len(o) - 1))          # sirena alla seconda lettura
        for periodo in (.5, .8, 1, 1.4, 2):
            for buio in (False, True):
                with self.subTest(periodo=periodo, buio=buio):
                    f = self.letture(2, periodo, 10, buio); o = self.corri(R * 10 + f)
                    self.assertEqual(o[1:10], [3] * 9); self.assertNotIn(1, o)                # dopo le rosse: mai sirena
                    o = self.corri(self.letture(2) + f); self.assertNotIn(1, o[-len(f) + (17 if buio else 9):])  # dopo le bianche: smette entro 3 s, 6 se le grigie non si leggono
        o = self.corri(R * 10 + self.letture(2, 1) + self.letture(2, 0, 8)); self.assertEqual(o[-1], 1); self.assertGreater(o[-24:].count(1), 6)  # visto di nuovo: riparte
        o = self.corri(R * 10 + V * 16); self.assertEqual(o[-1], 0)
    def test_da_libero_basta_una_stella_bianca(self):
        for sf in ((10, 12, 15), (40, 42, 45), (120, 118, 110)):
            v, b, g = ((self.angolo(c, sfondo=sf, icone=k), .35) for c, k in (((), 0), ([self.BIANCA], 0), ([self.GRIGIA], 2)))
            o = self.corri([v] * 10 + [b] * 10); self.assertEqual(o[11:], [1] * 9)
            o = self.corri([v] * 10 + [g] * 10 + [b] * 15); self.assertNotIn(1, o[:21]); self.assertEqual(o[-1], 1)  # grigia all'inizio, poi bianca
    def test_una_grigia_isolata_non_ferma_la_sirena(self):
        g = [(self.angolo([self.GRIGIA] * 2, sfondo=(40, 42, 45)), .35)]; o = self.corri(self.letture(2) + g + self.letture(2)); self.assertEqual(set(o[1:]), {1})
    def test_due_letture_perse_non_fermano_la_sirena(self):  # visto in partita il 28/12/2026: prima stella 56/60/66
        v = [(self.angolo((), sfondo=(56, 60, 66)), .35)]; b = self.letture(1, s=1); self.assertEqual(set(self.corri(self.letture(1) + v + b + v + self.letture(1))[1:]), {1})
    def test_colori_dei_video_sdr(self):
        self.BIANCA = (220, 220, 218); self.assertEqual(self.leggi(self.angolo([self.BIANCA] * 4)), (2, 4))
    def test_una_lettura_sola_non_basta(self): self.assertEqual(sum(self.segui([(self.angolo(), 2), (self.angolo([self.BIANCA]), .5), (self.angolo(), 5)])), 0)
    def test_grigia_mantiene_ma_non_inizia(self):
        g = self.angolo([self.GRIGIA], sfondo=(30, 32, 35)); self.assertEqual(sum(self.segui([(g, 5)])), 0); self.assertTrue(self.segui([(self.angolo([self.BIANCA]), 2), (g, 30)])[-1])
    def test_mappa_mantiene_e_poi_libero(self):
        b, m, v = self.angolo([self.BIANCA] * 2), self.angolo(sfondo=(28, 30, 43), rumore=0), self.angolo()
        o = self.segui([(b, 2), (m, 60), (b, 2)]); self.assertTrue(all(o[1:])); self.assertEqual(sum(self.segui([(m, 20)])), 0)
        o = self.segui([(b, 2), (v, 16)]); self.assertTrue(o[8]); self.assertFalse(o[-1])

class Uscita(unittest.TestCase):
    def applica(self, t, base=30):
        import ctypes; o = ctypes.create_string_buffer(bytes([base]) * 84, 84); L.applica(o, t); return o.raw
    def test_impulso_caldo_che_svanisce(self):
        L.zero(1); t = 1000000
        for q in [scena()] * 20 + [scena(macchia=(30, 20, 15, FUOCO))] * 2: t += FPS; L.guarda(q, W, H, t)
        a, b, c = self.applica(t), self.applica(t + 200000), self.applica(t + 460000); m = 14 * 3
        self.assertGreater(a[m], 150); self.assertGreater(a[m], a[m + 2]); self.assertGreater(a[m], b[m]); self.assertEqual(c, bytes([30]) * 84)
        self.assertTrue(all(v >= 30 for v in a))
    def test_lampo_riconosciuto_ma_non_mostrato(self):
        L.zero(1); t = 1000000; e = []; s = scena(luce=.5)
        for q in [s] * 20 + [bytes(min(255, v + 200) for v in s)] * 3: t += FPS; e.append(L.guarda(q, W, H, t))
        self.assertIn(2, e); self.assertEqual(self.applica(t), bytes([30]) * 84)
    def test_polizia_rosso_a_sinistra_blu_a_destra(self):
        L.zero(2); L.polizia(1); u = [self.applica(1000000 + i * FPS) for i in range(180)]
        sx, dx = [o[9] for o in u[60:]], [o[25 * 3 + 2] for o in u[60:]]
        self.assertGreater(max(sx), 120); self.assertGreater(max(dx), 120); self.assertTrue(all(min(a, b) < 30 for a, b in zip(sx, dx)))
        self.assertLess(max(abs(a - b) for s in (sx, dx) for a, b in zip(s, s[1:])), 25)  # niente scatti
        alti = [v > 60 for v in sx]; self.assertLessEqual(sum(b and not a for a, b in zip(alti, alti[1:])), 2)  # circa 1 al secondo in 2 s
        L.polizia(0); self.assertEqual([self.applica(8000000 + i * FPS) for i in range(60)][-1], bytes([30]) * 84)

class Respiro(unittest.TestCase):
    def test_rosso_lento_e_tenue(self):
        L.zero(2); L.polizia(2); u = [Uscita.applica(self, 1000000 + i * FPS, 60) for i in range(600)]; r = [o[0] for o in u]
        self.assertTrue(85 < max(r) < 115, max(r)); self.assertLess(max(abs(a - b) for a, b in zip(r, r[1:])), 4); self.assertTrue(any(o[1] >= 58 for o in u[240:]))  # fra un respiro e l'altro torna il gioco
        cime = [i for i in range(1, 540) if r[i] == max(r) and r[i - 1] < r[i]]; self.assertAlmostEqual((cime[-1] - cime[0]) * FPS / 4e6, 1, delta=.1)

    def test_visibile_su_tutta_la_striscia_anche_su_scene_chiare(self):
        import ctypes; scena = b"".join(bytes(c) for c in ((255, 255, 255), (120, 180, 255), (10, 10, 12), (90, 200, 60))) * 7
        for modo in (2, 1):
            L.zero(2); L.polizia(modo); u = []
            for i in range(300): o = ctypes.create_string_buffer(scena, 84); L.applica(o, 1000000 + i * FPS); u.append(o.raw)
            for z in range(28):
                c = 2 if modo == 1 and 14 <= z else 0  # sirena: blu a destra
                with self.subTest(modo=modo, z=z): self.assertTrue(any(o[z * 3 + c] > 60 and o[z * 3 + c] > 1.5 * max(v for k, v in enumerate(o[z * 3:z * 3 + 3]) if k != c) for o in u[60:]))

class Profilo(unittest.TestCase):
    def test_scelte_dalla_box(self):
        st = {}
        class R(http.server.BaseHTTPRequestHandler):
            def do_GET(s): b = st.get(s.path); s.send_response(200 if b else 404); s.end_headers(); s.wfile.write(b or b"no")
            def log_message(s, *a): pass
        srv = http.server.HTTPServer(("127.0.0.1", 0), R); threading.Thread(target=srv.serve_forever, daemon=True).start()
        self.addCleanup(srv.server_close); self.addCleanup(srv.shutdown)
        u = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); u.bind(("127.0.0.1", 0)); self.addCleanup(u.close)
        p = subprocess.Popen([TMP.name + "/tvambi", "--host", "127.0.0.1", "--port", str(u.getsockname()[1]), "--pattern", "sides", "--map-box", "--map-every", "1",
                              "--map-port", str(srv.server_port)], stderr=subprocess.PIPE, text=True)
        time.sleep(1.3); m = b'{"rev":"0000000%d","gamma":%s,"lampi":%s,"polizia":false,"intensita":%s}'
        for v in ((1, b"0.60", b"true", b"80"), (1, b"0.60", b"true", b"80"), (2, b"0.1", b"true", b"80"), (3, b"0.60", b"1", b"80"), (4, b"0.60", b"true", b"900"), (5, b"0.50", b"false", b"70")):
            st["/tv.json"] = m % v; time.sleep(1.3)
        st["/tv.json"] = b"{"; time.sleep(1.2); p.terminate(); e = p.communicate(timeout=5)[1]; self.assertEqual(p.returncode, 0)
        self.assertEqual(re.findall(r"profilo della box: gamma (\S+), lampi (\d), polizia (\d), intensita' (\d+)", e), [("0.60", "1", "0", "80"), ("0.50", "0", "0", "70")], e)

class Parallelo(unittest.TestCase):
    def test_stelle_in_un_thread_a_parte(self):
        exe = TMP.name + "/tsan"; subprocess.run(["cc", "-O1", "-g", "-fsanitize=thread", "-o", exe, str(QUI / "tvambi.c"), "-ldl", "-lpthread", "-lm"], check=True)
        u = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); u.bind(("127.0.0.1", 0)); u.settimeout(2); self.addCleanup(u.close)
        p = subprocess.Popen([exe, "--host", "127.0.0.1", "--port", str(u.getsockname()[1]), "--pattern", "finta", "--fx", "polizia", "--order", "RGB", "--seconds", "6"], stderr=subprocess.PIPE, text=True)
        d = []; fine = time.monotonic() + 5.5
        while time.monotonic() < fine: d.append(u.recv(999))
        e = p.communicate(timeout=5)[1]; self.assertEqual(p.returncode, 0, e); self.assertNotIn("ThreadSanitizer", e); self.assertIn("polizia: inseguito, stelle 1", e); self.assertIn("immagini sbagliate 0", e)
        self.assertGreater(len(d), 5.5 * 55); self.assertTrue(any(x[9] > x[11] + 100 for x in d[-120:])); self.assertTrue(any(x[77] > x[75] + 100 for x in d[-120:]))
    def test_solo_con_l_ingresso_dei_giochi(self):
        exe = TMP.name + "/tvsrc"; subprocess.run(["cc", "-O2", "-o", exe, str(QUI / "tvambi.c"), "-ldl", "-lpthread", "-lm"], check=True)
        info = Path(TMP.name) / "src"; riga = "ActiveSrc(UI)                  %d (10:HDMI1)\n"
        def parti(testo):
            info.write_text(testo) if testo else info.unlink(missing_ok=True)
            u = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); u.bind(("127.0.0.1", 0)); u.settimeout(2); self.addCleanup(u.close)
            return u, subprocess.Popen([exe, "--host", "127.0.0.1", "--port", str(u.getsockname()[1]), "--pattern", "finta", "--fx", "polizia,lampi", "--fx-src", "11", "--bridge-info", str(info), "--order", "RGB", "--seconds", "8"], stderr=subprocess.PIPE, text=True)
        def colorata(u, s):
            fine = time.monotonic() + s; si = False
            while time.monotonic() < fine: x = u.recv(999); si |= any(max(x[i:i+3]) - min(x[i:i+3]) > 60 for i in range(0, len(x), 3))
            return si
        u, p = parti(riga % 11); self.assertTrue(colorata(u, 4))        # Xbox: sirena
        info.write_text(riga % 12); colorata(u, 1.5); self.assertFalse(colorata(u, 1.5))  # Fire Stick: colori normali
        e = p.communicate(timeout=9)[1]; self.assertIn("altro ingresso: effetti spenti", e); self.assertIn("polizia: inseguito", e)
        for testo in (riga % 12, "", None):                             # altro ingresso, file vuoto, file assente
            u, p = parti(testo); self.assertFalse(colorata(u, 4)); p.terminate(); self.assertNotIn("polizia:", p.communicate(timeout=5)[1])

class Raccolta(unittest.TestCase):
    def registra(self, *a): return subprocess.run([TMP.name + "/tvambi", "--record", "500", "--seconds", "2", *a], capture_output=True)
    def test_flusso_e_file(self):
        r = self.registra("--pattern", "sides", "--bridge-src", "0"); self.assertEqual(r.returncode, 0, r.stderr)
        c = Path(TMP.name) / "s"; n = raccogli.raccogli(io.BytesIO(r.stdout[:-5]), c, 1e9); self.assertGreater(n[0], 80); self.assertEqual(n[1:], [1, 1])  # le grandi uguali si tengono una volta
        self.assertEqual(len(list(c.glob("*_intera.*")) + list(c.glob("*_angolo.*"))), 2)
        v = subprocess.run(["python3", str(QUI / "replay.py"), str(c)], capture_output=True, text=True); self.assertIn("0 effetti", v.stdout, v.stderr)
    def test_collegamento_lento_perde_le_grandi_non_le_piccole(self):
        import os; p = subprocess.Popen([TMP.name + "/tvambi", "--record", "200", "--fps", "30", "--seconds", "5", "--pattern", "sides", "--bridge-src", "0"], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        d = bytearray(); fd = p.stdout.fileno()
        while b := os.read(fd, 50000): d += b; time.sleep(.025)  # meno di 2 MB/s, ne servirebbero 7
        e = p.stderr.read().decode(); p.wait(5); p.stdout.close(); p.stderr.close()
        v = [(k, us) for k, _, _, us, _ in raccogli.leggi(io.BytesIO(d))]; t = [us for k, us in v if k == 0]
        self.assertGreater(len(t), 140, e); self.assertLess(max(b - a for a, b in zip(t, t[1:])), 100000); self.assertIn("perse 0 piccole", e); self.assertNotIn("0 grandi", e.split(" e ")[-1][:8])
    def test_protetta_o_altro_ingresso_non_registra(self):
        info = Path(TMP.name) / "i"; info.write_text("ActiveSrc(UI)                  12 (10:HDMI1)\n")
        self.assertEqual(self.registra("--pattern", "protetta", "--bridge-src", "0").stdout, b"")
        self.assertEqual(self.registra("--pattern", "sides", "--bridge-src", "10", "--bridge-info", str(info)).stdout, b"")
        self.assertNotEqual(self.registra("--pattern", "sides", "--bridge-src", "12", "--bridge-info", str(info)).stdout, b"")
    def test_spazio_massimo(self):
        r = self.registra("--pattern", "sides", "--bridge-src", "0"); self.assertLess(raccogli.raccogli(io.BytesIO(r.stdout), Path(TMP.name) / "p", 100)[0], 80)
if __name__ == "__main__": unittest.main()

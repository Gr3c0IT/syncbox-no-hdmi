#!/usr/bin/env python3
"""Comprime le pagine in components/hdmi_syncbox/*_page.h, con style.css, menu.html e language.js comuni.

Da rilanciare dopo ogni modifica in questa cartella.
Per aggiungere una lingua: copiare languages/en.json in languages/<codice>.json (fr, de, es...), tradurre i valori e "_nome",
lasciando le chiavi in italiano e i segnaposto {0} {1}. Se manca un testo, questo programma lo elenca e si ferma.
"""
import gzip
import json
import re
from html.parser import HTMLParser
from pathlib import Path

here = Path(__file__).resolve().parent
code = here.parent / "components/hdmi_syncbox"
SAME = {"Sync Box", "Ambilight", "Home", "…", "‹", "›", "."}  # Uguali in ogni lingua.
# Messaggi che la pagina riceve dalla box.
FROM_BOX = {"home": ["profiles.cpp", "alexa_server.cpp"], "mappa": [], "aggiorna": ["update_server.cpp", "esp_update.h", "hdmi_syncbox.cpp"]}
STRING = r"'((?:[^'\\]|\\.)*)'"


class Texts(HTMLParser):
    def __init__(self, page):
        super().__init__()
        self.found, self.skip = set(), False
        self.feed(page)

    def handle_starttag(self, tag, attrs):
        self.skip = tag in ("script", "style")
        self.found.update(v for k, v in attrs if k in ("aria-label", "placeholder"))

    def handle_endtag(self, tag):
        self.skip = False

    def handle_data(self, data):
        if not self.skip and data.strip():
            self.found.add(data.strip())


def needed(page, html):
    """Testi da tradurre in una pagina."""
    texts = Texts(html).found
    script = html[html.index("<script>") :]
    literals = set()
    for start in (r"\bT\(", r"\bsay\(", r"\bstep\(", r"\bthrow ?", r"\breturn", r"=", r"\?", r":", r"\[", r","):
        literals.update(re.findall(start + STRING, script))
    literals = {x.replace("\\'", "'") for x in literals}
    # Una frase in italiano: maiuscola iniziale o spazio, e nessun simbolo da codice.
    texts |= {x for x in re.findall(r"T\(" + STRING, script)}
    texts |= {x for x in literals if re.match(r"^[A-ZÀÈ0][^/#;=_]*[ a-zàèìòù][^/#;=_]*$|^[a-zè]+ [^/#;=_]*$", x)}
    texts = {x.replace("\\'", "'") for x in texts}
    for name in FROM_BOX[page]:
        source = (code / name).read_text()
        texts.update(re.findall(r'(?:fail_?\(|cancel_esp_update\(|bk_error_ = |: |send\(4\d\d, "text/plain", |return )"([A-Z][^"\\]* [^"\\]*)"', source))
    return {x for x in texts if x not in SAME and not english(x) and re.search(r"[a-zàèìòù]", x)}


def english(text):
    """Nomi interni di entità ed effetti, che non si traducono."""
    return text in {
        "Rainbow", "Rainbow fast", "Color wipe", "Scan", "Twinkle", "Random twinkle", "Fireworks", "Flicker", "Breathing",
        "Wave", "None", "Restart", "Content-Type", "no data from ESP32", "no signal", "Restart in safe mode",
        "Ambilight brightness", "Ambilight smoothing", "Ambilight cut detection", "Ambilight cut boost", "Color: saturation",
        "Color: gamma", "TV: shadow curve", "Game effects: flashes", "Game effects: police", "Game effects: intensity",
        "HyperHDR / UDP", "Standby (no source)", "Waiting for a picture", "NOT running", "NOT saved", "X-Offset", "X-Session", "set line",
    }  # fmt: skip


def main():
    style = (here / "style.css").read_text().replace("\n", "")
    menu = (here / "menu.html").read_text().strip()
    script = "\n".join(x for x in (here / "language.js").read_text().strip().split("\n") if not x.startswith("//"))
    tables = {f.stem: json.loads(f.read_text()) for f in sorted((here / "languages").glob("*.json"))}
    used, problems = set(), []
    for page, name in (("home", "home"), ("mappa", "map"), ("aggiorna", "update")):
        html = (here / f"{name}.html").read_text()
        for mark in ("/*STILE*/", "<!--MENU-->", "/*LINGUA*/"):
            assert html.count(mark) == 1, f"{name}.html: manca {mark}"
        html = html.replace("/*STILE*/", style)
        html = html.replace("<!--MENU-->", menu.replace(f'data-p="{page}"', 'class="on" aria-current="page"'))
        texts = needed(page, html)
        used |= texts
        languages = {"it": {"n": "Italiano"}}
        for lang, table in tables.items():
            problems += [f"{lang}.json, {page}: manca {t!r}" for t in sorted(texts - table.keys())]
            for t in texts & table.keys():
                if sorted(re.findall(r"\{\d\}", t)) != sorted(re.findall(r"\{\d\}", table[t])):
                    problems.append(f"{lang}.json: segnaposto diversi in {t!r}")
            languages[lang] = {"n": table["_nome"], "t": {t: table[t] for t in sorted(texts & table.keys())}}
        data = json.dumps(languages, ensure_ascii=False, separators=(",", ":")).replace("</", "<\\/")
        html = html.replace("/*LINGUA*/", script.replace("/*LINGUE*/", data))
        packed = gzip.compress(html.encode(), 9, mtime=0)
        rows = "\n".join(
            "    " + " ".join(f"0x{b:02x}," for b in packed[i : i + 16]) for i in range(0, len(packed), 16)
        )
        (code / f"{name}_page.h").write_text(
            f"#pragma once\n// Generated from web/{name}.html by web/generate.py\n\n#include <cstdint>\n\n"
            f"namespace esphome::hdmi_syncbox {{\n\nstatic const uint8_t {name.upper()}_PAGE_GZ[] = {{\n"
            f"{rows}\n}};\n\n}}  // namespace esphome::hdmi_syncbox\n"
        )
        print(page, len(packed), "byte,", len(texts), "testi")
    for lang, table in tables.items():
        problems += [f"{lang}.json: non usato {t!r}" for t in sorted(table.keys() - used - {"_nome"})]
    if problems:
        raise SystemExit("\n".join(problems))


if __name__ == "__main__":
    main()

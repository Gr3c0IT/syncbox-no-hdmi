#!/usr/bin/env python3
"""Comprime le pagine in components/hdmi_syncbox/*_page.h, con stile.css e menu.html comuni.

Da rilanciare dopo ogni modifica in questa cartella.
"""
import gzip
from pathlib import Path

here = Path(__file__).resolve().parent
style = (here / "stile.css").read_text().replace("\n", "")
menu = (here / "menu.html").read_text().strip()
for page, name in (("home", "home"), ("mappa", "map"), ("aggiorna", "update")):
    html = (here / f"{page}.html").read_text()
    for mark in ("/*STILE*/", "<!--MENU-->"):
        assert html.count(mark) == 1, f"{page}.html: manca {mark}"
    html = html.replace("/*STILE*/", style)
    html = html.replace("<!--MENU-->", menu.replace(f'data-p="{page}"', 'class="on" aria-current="page"'))
    data = gzip.compress(html.encode(), 9, mtime=0)
    rows = "\n".join(
        "    " + " ".join(f"0x{b:02x}," for b in data[i : i + 16]) for i in range(0, len(data), 16)
    )
    (here.parent / f"components/hdmi_syncbox/{name}_page.h").write_text(
        f"#pragma once\n// Generated from web/{page}.html by web/genera.py\n\n#include <cstdint>\n\n"
        f"namespace esphome::hdmi_syncbox {{\n\nstatic const uint8_t {name.upper()}_PAGE_GZ[] = {{\n"
        f"{rows}\n}};\n\n}}  // namespace esphome::hdmi_syncbox\n"
    )
    print(page, len(data), "byte")

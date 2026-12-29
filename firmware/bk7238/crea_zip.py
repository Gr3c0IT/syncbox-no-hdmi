#!/usr/bin/env python3
"""Crea lo zip da caricare nella pagina http://IP/aggiorna.

Uso: python crea_zip.py uscita.zip firmware.uf2=0.4.0-uso esp32.bin=14.7 [altri file da allegare]

La versione dopo "=" finisce in versioni.json con l'impronta del file: la pagina la mostra e la confronta dopo il riavvio.
"""
import hashlib
import json
import sys
import zipfile
import zlib
from pathlib import Path

output, *items = sys.argv[1:]
versions, sums = {}, []
with zipfile.ZipFile(output, "w", zipfile.ZIP_DEFLATED) as archive:
    for item in items:
        path, _, version = item.partition("=")
        data = Path(path).read_bytes()
        if version:
            key = hashlib.md5(data).hexdigest() if path.endswith(".uf2") else f"{zlib.crc32(data):08x}"
            versions[key] = version
            sums.append(f"{hashlib.sha256(data).hexdigest()}  {Path(path).name}\n")
        archive.writestr(Path(path).name, data)
    archive.writestr("versioni.json", json.dumps(versions, indent=1))
    archive.writestr("SHA256SUMS", "".join(sums))

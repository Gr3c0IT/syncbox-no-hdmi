#!/usr/bin/env python3
"""Scrittura e ripristino del modulo Wi-Fi BK7238 della Sync Box (flash Puya P25Q16H).

  bk7238.py controlla BACKUP                       non usa la seriale, legge solo il file
  bk7238.py scrivi    BACKUP FIRMWARE [-p PORTA]   scrive il firmware da 0x11000
  bk7238.py ripristina BACKUP [-p PORTA]           riporta la flash al contenuto del backup

Scrive a blocchi di 256 byte e 115200 baud: su BK7238 con questa flash le scritture da 4 KB possono
bloccarsi a meta'. Il metodo viene da github.com/Aymendje/s06-t1-3s-esphome (MIT, (c) 2026 Aymen Djellal).
Il bootloader (0x000000-0x010FFF) non viene mai scritto, nemmeno nel ripristino.
"""
import argparse, hashlib, sys, time
from pathlib import Path
from zlib import crc32

APP = 0x11000
SECTOR = 0x1000
FLASH = 0x200000
APP_END = 0x12C000          # fine partizione app nello schema Tuya T1
RF = 0x1E3000               # calibrazione radio e MAC nello schema Tuya T1
T1_CRC = 0xF42F8C32         # bootloader Tuya T1 2.0.0
PUYA = bytes([0x85, 0x20, 0x15])
# Vettori ARM all'inizio di un'applicazione BK72xx non cifrata (byte 4-7: ldr pc, [pc, #0x14])
APP_VECTOR = bytes.fromhex("14f09fe5")


def stop(msg):
    sys.exit(f"\nFERMO: {msg}")


def boot_crc_ok(data):
    # Il ROM calcola il CRC a estremo incluso (257 byte), altri protocolli a estremo escluso (256)
    return T1_CRC in (crc32(data[:257]), crc32(data[:256]))


def load_backup(path):
    data = Path(path).read_bytes()
    print(f"Backup:     {path}\n  SHA-256   {hashlib.sha256(data).hexdigest()}")
    if len(data) != FLASH:
        stop(f"il backup e' di {len(data)} byte, attesi {FLASH}")
    boot = boot_crc_ok(data)
    rf = data[RF:RF + 4] == b"TLV\0"
    print(f"  bootloader Tuya T1 2.0.0: {'SI' if boot else 'NO, CRC ' + hex(crc32(data[:257])) + ' / ' + hex(crc32(data[:256]))}")
    print(f"  calibrazione radio a 0x{RF:X}: {'SI' if rf else 'NO'}")
    plain = data[APP + 3] == 0xEA and data[APP + 4:APP + 8] == APP_VECTOR
    print(f"  applicazione originale non cifrata: {'SI' if plain else 'NO, primi byte ' + data[APP:APP + 8].hex()}")
    if not boot or not rf or not plain:
        stop("il modulo non corrisponde allo schema per cui e' stato compilato il firmware. Non scrivere nulla.")
    return data


def load_firmware(path):
    data = Path(path).read_bytes()
    print(f"Firmware:   {path}\n  SHA-256   {hashlib.sha256(data).hexdigest()}")
    if data[3] != 0xEA or data[4:8] != APP_VECTOR:
        stop("questo file non e' un'immagine applicazione BK72xx per 0x11000")
    if APP + len(data) > APP_END:
        stop("il firmware supera la partizione app")
    print(f"  occupa 0x{APP:06X}-0x{APP + len(data) - 1:06X}")
    return data


def pad(b):
    return b + b"\xff" * (SECTOR - len(b))


def link(port, timeout):
    import ltchiptool  # noqa: F401  va importato per primo
    from bk7231tools.serial import BK7231Serial

    print(f"\nPorta {port}, 115200 baud. In attesa del chip per {timeout:.0f} s:"
          "\n  tocca CEN con GND per un istante, oppure stacca e riattacca la spina 12 V della box.", flush=True)
    bk = BK7231Serial(port=port, baudrate=115200, link_baudrate=115200, link_timeout=timeout, cmnd_timeout=3.0)
    bk.info = lambda *m: print(" ", *m, flush=True)
    try:
        bk.connect()
        return bk
    except Exception:
        bk.close()
        raise


def check_chip(bk, backup):
    if (bk.bk_chip_id or 0) != 0x7238:
        stop(f"chip ID {bk.bk_chip_id and hex(bk.bk_chip_id)}, atteso 0x7238")
    if bytes(bk.flash_params["id"]) != PUYA:
        stop(f"flash ID {bytes(bk.flash_params['id']).hex()}, attesa 852015")
    # Il bootloader e la calibrazione nel chip devono essere quelli del backup: stessa scheda, backup valido.
    for name, a, b in (("bootloader", 0, APP), ("calibrazione radio", RF, RF + SECTOR)):
        for s in range(a, b, SECTOR):
            if bk.read_flash_range_crc(s, s + SECTOR) != crc32(backup[s:s + SECTOR]):
                stop(f"{name} nel chip diverso dal backup a 0x{s:06X}. Nulla e' stato scritto.")
    print("  chip, flash, bootloader e calibrazione corrispondono al backup", flush=True)


def write_sector(bk, addr, blk, chunk):
    from bk7231tools.serial.base import EraseSize
    from bk7231tools.serial.base.packets import BkFlashWriteCmnd

    bk.drain()
    bk.flash_erase_block(addr, EraseSize.SECTOR_4K)
    for i in range(0, SECTOR, chunk):
        part = blk[i:i + chunk]
        if part.strip(b"\xff"):
            bk.command(BkFlashWriteCmnd(addr + i, part))
    bk.check_crc(addr, blk)


def program(port, timeout, backup, image, start, reboot=True, linker=link):
    """Rende la flash da `start` uguale a `image`; settori gia' uguali saltati, quindi si puo' rilanciare."""
    if start < APP:
        stop("indirizzo nel bootloader")
    sectors = [(start + i, pad(image[i:i + SECTOR])) for i in range(0, len(image), SECTOR)]
    bk = linker(port, timeout)
    try:
        check_chip(bk, backup)
        bk.flash_unprotect()
        t0, written, n, chunk, fails = time.time(), 0, 0, 256, 0
        while n < len(sectors):
            addr, blk = sectors[n]
            try:
                if bk.read_flash_range_crc(addr, addr + SECTOR) != crc32(blk):
                    write_sector(bk, addr, blk, chunk)
                    written += 1
            except ValueError as e:
                fails += 1
                if fails > 4:
                    stop(f"troppi errori, ultimo a 0x{addr:06X}: {e}. Rilancia lo stesso comando: riprende da qui.")
                if fails >= 2 and chunk > 64:
                    chunk //= 2
                print(f"\n  errore a 0x{addr:06X}: {e}. Ricollego, blocchi da {chunk} byte.", flush=True)
                bk.close()
                bk = linker(port, timeout)
                check_chip(bk, backup)
                bk.flash_unprotect()
                continue
            n += 1
            fails = 0          # conta solo gli errori di fila sullo stesso settore
            if n % 16 == 0 or n == len(sectors):
                print(f"  0x{addr:06X}  {100 * n // len(sectors):3d}%  {time.time() - t0:5.0f} s", flush=True)
        print(f"Scritti {written} settori, {len(sectors) - written} gia' uguali. Verifica finale...", flush=True)
        for addr, blk in sectors:
            if bk.read_flash_range_crc(addr, addr + SECTOR) != crc32(blk):
                stop(f"verifica fallita a 0x{addr:06X}. Rilancia lo stesso comando.")
        print("VERIFICA OK: tutti i settori corrispondono.", flush=True)
        if reboot:
            bk.reboot_chip()
            print("Chip riavviato.")
    finally:
        bk.close()


def confirm(word):
    if input(f"\nScrivi {word} e premi Invio per procedere: ").strip() != word:
        stop("annullato, nulla e' stato scritto.")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    s = p.add_subparsers(dest="cmd", required=True)
    c = s.add_parser("controlla"); c.add_argument("backup")
    w = s.add_parser("scrivi"); w.add_argument("backup"); w.add_argument("firmware")
    r = s.add_parser("ripristina"); r.add_argument("backup")
    for x in (w, r):
        x.add_argument("-p", "--porta", default="/dev/ttyUSB0")
        x.add_argument("-t", "--attesa", type=float, default=120)
    a = p.parse_args()
    backup = load_backup(a.backup)
    if a.cmd == "controlla":
        print("\nOK: il backup e' compatibile con questo firmware.")
        return
    if a.cmd == "scrivi":
        image = load_firmware(a.firmware)
        confirm("SCRIVI")
    else:
        image = backup[APP:]
        confirm("RIPRISTINA")
    try:
        program(a.porta, a.attesa, backup, image, APP)
    except TimeoutError:
        stop("il chip non ha risposto. Controlla GND, TX/RX incrociati e ripeti il riavvio.")


if __name__ == "__main__":
    main()

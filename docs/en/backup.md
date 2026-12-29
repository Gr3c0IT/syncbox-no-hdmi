# Back up the factory firmware

[Italiano](../backup.md)

Do this **before writing anything**. It is the only way back to the factory firmware.

## Why there is no backup to download

- The firmware belongs to the manufacturer.
- A dump holds data from one specific box: its Tuya identity, radio address and possibly the Wi-Fi password. **Do not publish or share yours.**
- Someone else's dump would not work for the Wi-Fi module anyway: `strumenti/bk7238.py` compares it with the chip and refuses to write if the radio calibration differs.

## Before you start

- Use a **3.3 V** USB serial adapter. Measure TXD before connecting it: about 3.3 V, never 5 V.
- Power the box from its own 12 V supply, with HDMI unplugged. **Never connect the board's 3V3 pad to the adapter.**
- Unplug the 12 V supply before soldering or measuring: the switch on the box does not cut power to the Wi-Fi module.
- Check that the board is marked `A4E32MGS02KR_V5`. Stop if it is not.

A labelled photo and the pad positions are in [board.md](board.md). Photos are in [matiserv's guide](https://github.com/matiserv/action-hdmi-sync-box#pcb-where-to-connect-and-what-to-press).

```bash
python3 -m venv ~/sb && source ~/sb/bin/activate     # Python 3.12 or later
pip install ltchiptool esptool esphome
mkdir -p backup                                      # ignored by git
```

## ESP32, header 5J1

Connect GND to GND, TXD to ESP_RX and RXD to ESP_TX. With the supply unplugged, hold **5S1**, apply power and release it after 3 seconds. Repeat this before every command.

```bash
esptool --chip esp32 -p /dev/ttyUSB0 -b 115200 --before no-reset --after no-reset read-flash 0 0x400000 backup/esp32-1.bin
esptool --chip esp32 -p /dev/ttyUSB0 -b 115200 --before no-reset --after no-reset read-flash 0 0x400000 backup/esp32-2.bin
```

## BK7238, Wi-Fi header

Connect GND to GND, TXD to TUYA_RX and RXD to TUYA_TX. Use [BK7231GUIFlashTool](https://github.com/openshwprojects/BK7231GUIFlashTool) on Windows, or on Linux with Mono:

1. Select chip `BK7238`, your port and 115200 baud.
2. Start a read only (*Do firmware backup (read) only*).
3. When "Getting bus" appears, short CEN to GND for a moment, or unplug and replug the 12 V supply.
4. Read it a second time, then copy both files to `backup/` as `bk7238-1.bin` and `bk7238-2.bin`.

## Check

```bash
sha256sum backup/*.bin
ls -l backup
python strumenti/bk7238.py controlla backup/bk7238-1.bin
```

| Check | Expected |
|---|---|
| Two reads of the same chip | identical hashes |
| ESP32 | 4194304 bytes |
| BK7238 | 2097152 bytes |
| `bk7238.py controlla` (check) | three `SI` (yes) and `OK` |

**Stop** if the two reads differ, a size is wrong or the script prints `FERMO` (stopped). Keep a copy on another device too.

Next: [installation](install.md).

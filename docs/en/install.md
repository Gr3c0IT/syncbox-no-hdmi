# Install and restore

[Italiano](../installazione.md)

For board `A4E32MGS02KR_V5`, with a BK7238 (T1-U-HL module, Puya P25Q16H flash) and an ESP32-D0WD-V3. Make your [backup](backup.md) first.

This procedure has been tested on **one box only**, with v0.1. Run the commands from the repository root. The scripts print in Italian; the words that matter are translated here.

| Chip | What gets written | Address | What stays |
|---|---|---|---|
| BK7238 | firmware built from these sources | 0x11000 | Tuya bootloader, radio calibration and address |
| ESP32 | matiserv v14.7 | 0x0 | nothing |

The LSC app and its voice commands stop working until you restore your backup.

Do not install OpenBeken: it would replace the Tuya bootloader, which this version needs for Wi-Fi updates. Vevsvevs also describes a first install over Wi-Fi without opening the box. We have not tried it, and it does not let you make a backup first.

## 1. Build the BK7238 firmware

```bash
cp firmware/bk7238/secrets.example.yaml firmware/bk7238/secrets.yaml
```

In `secrets.yaml`, replace each `cambiami` with your own password of at least 8 characters. Your home Wi-Fi does not go here: you enter it from your phone on first start.

To give the strip an English name for Alexa, change `alexa_name` in `firmware/bk7238/hdmi_syncbox.yaml`, for example to "TV lights".

For the first flash, set `log_baud: "115200"` in `firmware/bk7238/hdmi_syncbox.yaml`, then:

```bash
esphome compile firmware/bk7238/hdmi_syncbox.yaml
B=firmware/bk7238/.esphome/build/hdmi-syncbox/.pioenvs/hdmi-syncbox
cp $B/image_bk7238_app.0x011000.crc banco_0x11000.bin
```

These commands are for the original strip. The experimental RGBW firmware uses `hdmi_syncbox_rgbw.yaml` and a strip with a [separate supply](rgbw.md). Install and test the RGB firmware first.

We used ESPHome 2026.12.2 and LibreTiny 1.14.0. **Compiled files contain your passwords: do not publish them.**

## 2. Flash the BK7238

Same wiring as the backup, 3V3 not connected.

```bash
python strumenti/bk7238.py scrivi backup/bk7238-1.bin banco_0x11000.bin -p /dev/ttyUSB0
```

1. Type `SCRIVI` (write) when asked.
2. While it waits, short CEN to GND for a moment, or unplug and replug the supply.
3. It must end with `VERIFICA OK` (verified). If it is interrupted, run the same command again and it resumes.

On your phone, join the `hdmi-syncbox-fallback` network with the `syncbox_fallback_password` you chose. Open `http://192.168.4.1`, enter your 2.4 GHz Wi-Fi and find the box's address in your router.

**Stop** if neither the network nor the page appears within two minutes, and restore the backup.

## 3. Flash the ESP32

Only once step 2 works. Hold 5S1 before applying power and release it after 3 seconds.

```bash
(cd firmware/esp32 && sha256sum -c SHA256SUMS)
esptool --chip esp32 -p /dev/ttyUSB0 -b 115200 --before no-reset --after no-reset \
  write-flash 0x0 firmware/esp32/syncbox_esp32_v14.7_full_0x0.bin
```

Expected: `Hash of data verified`. Restart without pressing 5S1.

## 4. Test updates before closing the box

Set `log_baud: "0"` again, rebuild and create the zip:

```bash
esphome compile firmware/bk7238/hdmi_syncbox.yaml
cp $B/firmware.uf2 rgb.uf2
python firmware/bk7238/crea_zip.py aggiornamento.zip rgb.uf2=0.9.2-rgb firmware/esp32/syncbox_esp32_v14.7_app_0x20000.bin=14.7
```

Open `http://BOX-IP/aggiorna`, pick the zip and enter `syncbox_ota_password`. Do not cut power or close the page until it reports the result. Updating the ESP32 from this page has not been tested on a real box yet. From a terminal it has:

```bash
export SYNCBOX_CONSOLE_PASSWORD=YOUR_CONSOLE_PASSWORD
python firmware/esp32/esp32_upload.py tcp://BOX-IP:2323 firmware/esp32/syncbox_esp32_v14.7_app_0x20000.bin
```

After a BK7238 update, wait two minutes before using this command.

## 5. Test the strip

```bash
python strumenti/prova_udp.py BOX-IP 60
```

With **Ambilight** on, colors move along the strip. Then [set up the TV](tv.md).

## If something goes wrong

| Problem | ESP32 | BK7238 |
|---|---|---|
| Upload interrupted | keeps the current version | keeps the current version |
| Corrupt file | rejected | rejected |
| Firmware keeps rebooting | goes back to the previous version, if there is one | after 5 failed starts it runs in a reduced mode |
| Crash in the first moments of startup | usually goes back to the previous version | **needs the cable** |
| Power lost during installation | only the active partition changes | **not verified, may need the cable** |

The ESP32 has a previous version only after its first Wi-Fi update. Until then the second partition is empty.

## Restore the factory firmware

You need your own backup. The two restores are independent, and **we have not run them on a real box yet**. Type `RIPRISTINA` (restore) when asked.

```bash
python strumenti/bk7238.py ripristina backup/bk7238-1.bin -p /dev/ttyUSB0
esptool --chip esp32 -p /dev/ttyUSB0 -b 115200 --before no-reset --after no-reset write-flash 0x0 backup/esp32-1.bin
```

## Security

The Home and Map pages have no password, so anyone on your home network can change the lights. Updates do ask for one. Never expose the box to the internet.

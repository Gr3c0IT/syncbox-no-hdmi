# Installazione e ripristino

Per la scheda `A4E32MGS02KR_V5`, con BK7238 (modulo T1-U-HL, flash Puya P25Q16H) ed ESP32-D0WD-V3. Prima va fatto il [backup](backup.md).

La procedura è stata provata su **una sola box**, con la v0.1. I comandi partono dalla cartella principale.

| Chip | Che cosa si scrive | Indirizzo | Che cosa resta |
|---|---|---|---|
| BK7238 | firmware compilato da questi sorgenti | 0x11000 | bootloader Tuya, calibrazione radio e indirizzo |
| ESP32 | matiserv v14.7 | 0x0 | niente |

L'app LSC e i suoi comandi vocali non funzionano più finché non si ripristina il backup.

Non installare OpenBeken: sostituirebbe il bootloader Tuya, necessario agli aggiornamenti Wi-Fi di questa versione. Vevsvevs descrive anche una prima installazione via Wi-Fi senza aprire la box: noi non l'abbiamo provata e non permette di fare prima il backup.

## 1. Compilare il firmware BK7238

```bash
cp firmware/bk7238/secrets.example.yaml firmware/bk7238/secrets.yaml
```

In `secrets.yaml` sostituire `cambiami` con tre password proprie, di almeno 8 caratteri. Il Wi-Fi di casa non si scrive qui: si inserisce dal telefono al primo avvio.

Per la prima scrittura, in `firmware/bk7238/hdmi_syncbox.yaml` impostare `log_baud: "115200"`, poi:

```bash
esphome compile firmware/bk7238/hdmi_syncbox.yaml
B=firmware/bk7238/.esphome/build/hdmi-syncbox/.pioenvs/hdmi-syncbox
cp $B/image_bk7238_app.0x011000.crc banco_0x11000.bin
```

Questi comandi sono per la striscia originale. Per il firmware RGBW, sperimentale, si usa `hdmi_syncbox_rgbw.yaml` e una striscia con [alimentatore separato](rgbw.md); conviene installare e provare prima quello RGB.

Versioni usate da noi: ESPHome 2026.12.2 e LibreTiny 1.14.0. **I file compilati contengono le password: non pubblicarli.**

## 2. Scrivere il BK7238

Stessi collegamenti del backup, 3V3 scollegato.

```bash
python strumenti/bk7238.py scrivi backup/bk7238-1.bin banco_0x11000.bin -p /dev/ttyUSB0
```

1. Scrivere `SCRIVI` quando richiesto.
2. Durante l'attesa toccare CEN con GND per un istante, oppure staccare e riattaccare la spina.
3. Fine corretta: `VERIFICA OK`. Se si interrompe, rilanciare lo stesso comando: riprende da solo.

Poi dal telefono entrare nella rete `hdmi-syncbox-fallback`, con la password `syncbox_fallback_password`. Aprire `http://192.168.4.1`, inserire il Wi-Fi a 2,4 GHz e trovare l'indirizzo della box nel router.

**Fermarsi** se dopo due minuti non compare né la rete né la pagina: passare al ripristino.

## 3. Scrivere l'ESP32

Solo quando il punto 2 funziona. Tenere premuto 5S1 prima di dare corrente e rilasciarlo dopo 3 secondi.

```bash
(cd firmware/esp32 && sha256sum -c SHA256SUMS)
esptool --chip esp32 -p /dev/ttyUSB0 -b 115200 --before no-reset --after no-reset \
  write-flash 0x0 firmware/esp32/syncbox_esp32_v14.7_full_0x0.bin
```

Atteso: `Hash of data verified`. Riavviare senza premere 5S1.

## 4. Provare gli aggiornamenti prima di chiudere la box

Rimettere `log_baud: "0"`, ricompilare e creare lo zip:

```bash
esphome compile firmware/bk7238/hdmi_syncbox.yaml
cp $B/firmware.uf2 rgb.uf2
python firmware/bk7238/crea_zip.py aggiornamento.zip rgb.uf2=0.9.2-rgb firmware/esp32/syncbox_esp32_v14.7_app_0x20000.bin=14.7
```

Aprire `http://IP/aggiorna`, scegliere lo zip e inserire `syncbox_ota_password`. Non togliere corrente e non chiudere la pagina fino all'esito. L'aggiornamento dell'ESP32 da questa pagina non è ancora stato provato su una box vera; da terminale sì:

```bash
export SYNCBOX_CONSOLE_PASSWORD=PASSWORD_CONSOLE
python firmware/esp32/esp32_upload.py tcp://IP:2323 firmware/esp32/syncbox_esp32_v14.7_app_0x20000.bin
```

Attendere due minuti dopo un aggiornamento del BK7238 prima di usare questo comando.

## 5. Provare la striscia

```bash
python strumenti/prova_udp.py IP 60
```

Con **Ambilight** acceso i colori scorrono sulla striscia. Poi preparare [la TV](../tv/README.md).

## Se qualcosa va storto

| Problema | ESP32 | BK7238 |
|---|---|---|
| Invio interrotto | resta la versione attuale | resta la versione attuale |
| File rovinato | scartato | scartato |
| Firmware che si riavvia di continuo | torna alla versione precedente, se ce n'è una | dopo 5 avvii falliti parte in modalità ridotta |
| Blocco nei primi istanti dell'avvio | di solito torna alla precedente | **serve il cavo** |
| Corrente tolta durante l'installazione | cambia solo la partizione attiva | **non verificato, può servire il cavo** |

La casella "versione precedente" dell'ESP32 vale solo dopo il primo aggiornamento via Wi-Fi: prima la seconda partizione è vuota.

## Ripristinare l'originale

Serve il proprio backup. I due ripristini sono indipendenti e **non li abbiamo ancora eseguiti su una box vera**.

```bash
python strumenti/bk7238.py ripristina backup/bk7238-1.bin -p /dev/ttyUSB0
esptool --chip esp32 -p /dev/ttyUSB0 -b 115200 --before no-reset --after no-reset write-flash 0x0 backup/esp32-1.bin
```

## Sicurezza

Le pagine Home e Mappa non hanno password: chi è nella rete di casa può cambiare le luci. Gli aggiornamenti la richiedono. Non aprire le porte della box verso Internet.

# Backup del firmware originale

[English](../en/backup.md)

Da fare **prima di scrivere qualsiasi cosa**: è l'unico modo per tornare al firmware di fabbrica.

## Perché non c'è un backup da scaricare

- Il firmware appartiene al produttore.
- Un backup contiene dati della singola scheda: identità Tuya, indirizzo radio e forse la password del Wi-Fi. **Non pubblicare né prestare il proprio.**
- Quello di un'altra box non servirebbe comunque per il modulo Wi-Fi: `tools/bk7238.py` lo confronta con il chip e rifiuta di scrivere se la calibrazione radio è diversa.

## Preparazione

- Adattatore USB-seriale a **3,3 V**. Misurare TXD prima di collegarlo: circa 3,3 V, mai 5 V.
- Box alimentata dal suo alimentatore a 12 V, HDMI scollegati. **Il 3V3 della scheda non va mai collegato all'adattatore.**
- Per saldare o misurare staccare la spina: l'interruttore della box non toglie corrente al modulo Wi-Fi.
- Controllare che la scheda sia `A4E32MGS02KR_V5`. Con un'altra sigla fermarsi.

Foto con le etichette e posizione dei contatti in [note sulla scheda](board.md); altre foto nella [guida di matiserv](https://github.com/matiserv/action-hdmi-sync-box#pcb-where-to-connect-and-what-to-press).

```bash
python3 -m venv ~/sb && source ~/sb/bin/activate     # Python 3.12 o successivo
pip install ltchiptool esptool esphome
mkdir -p backup                                      # cartella ignorata da git
```

## ESP32, connettore 5J1

Collegare GND con GND, TXD con ESP_RX, RXD con ESP_TX. A spina staccata tenere premuto **5S1**, dare corrente, rilasciare dopo 3 secondi. Ripetere la manovra prima di ogni comando.

```bash
esptool --chip esp32 -p /dev/ttyUSB0 -b 115200 --before no-reset --after no-reset read-flash 0 0x400000 backup/esp32-1.bin
esptool --chip esp32 -p /dev/ttyUSB0 -b 115200 --before no-reset --after no-reset read-flash 0 0x400000 backup/esp32-2.bin
```

## BK7238, connettore Wi-Fi

Collegare GND con GND, TXD con TUYA_RX, RXD con TUYA_TX. Usare [BK7231GUIFlashTool](https://github.com/openshwprojects/BK7231GUIFlashTool), su Windows o su Linux con Mono:

1. scegliere il chip `BK7238`, la porta e 115200 baud;
2. avviare la sola lettura (*Do firmware backup (read) only*);
3. quando compare "Getting bus", toccare CEN con GND per un istante oppure staccare e riattaccare la spina a 12 V;
4. ripetere la lettura e copiare i due file in `backup/` come `bk7238-1.bin` e `bk7238-2.bin`.

## Controllo

```bash
sha256sum backup/*.bin
ls -l backup
python tools/bk7238.py controlla backup/bk7238-1.bin
```

| Controllo | Atteso |
|---|---|
| Due letture dello stesso chip | impronte identiche |
| ESP32 | 4194304 byte |
| BK7238 | 2097152 byte |
| `bk7238.py controlla` | tre `SI` e `OK` |

**Fermarsi** se le due letture sono diverse, se la dimensione è sbagliata o se compare `FERMO`. Conservare una copia anche su un altro dispositivo.

Poi: [installazione](install.md).

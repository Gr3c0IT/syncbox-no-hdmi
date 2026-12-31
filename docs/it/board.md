# Scheda

[English](../en/board.md)

Fonti: foto del 27/12/2026, log seriale ed esptool del 28/12/2026.

<img src="../images/board-it.webp" alt="Lato componenti della scheda con le etichette: HK32C030C8T7, ESP32-D0WD-V3 e la sua flash, connettore seriale 5J1, pulsante BOOT 5S1, modulo Wi-Fi T1-U-HL con il BK7238, ingresso 12 V, porte HDMI, GSV2002, uscita della striscia, connettore seriale 6J2">

*Lato componenti, unito da quattro foto al microscopio. Il bordo in basso a destra era fuori dalle inquadrature, quindi 6J2 si vede solo in parte. Numero di serie e codice QR del modulo sono coperti.*

**L'uscita della striscia LED ha la forma di una porta USB ma porta 12 V: non collegarci mai PC, telefoni o chiavette.** I suoi quattro contatti, da sinistra a destra in questa foto: +12 V comandati, consenso ai 12 V, dati, GND.

## Componenti

- PCB `A4E32MGS02KR_V5`, 2022-08-21
- ESP32-D0WD-V3 rev v3.1, 240 MHz, quarzo 40 MHz; flash 25VQ32BSIG da 4 MB, 3,3 V, DIO
- BK7238 su modulo Wi-Fi T1-U-HL; flash Puya P25Q16HBK da 2 MB, ID 852015
- HDMI GSV2002, convertitore MX9291, microcontrollore HDMI HK32C030C8T7
- Alimentatore HS24J-120150-AG, 12 V 1,5 A

### Chip da vicino

<img src="../images/chip-it.webp" width="800" alt="Primi piani di sei chip: ESP32-D0WD-V3, modulo T1-U-HL con il BK7238, GSV2002, MX9291, HK32C030C8T7 e flash 25VQ32BSIG">

L'MX9291 è sul retro della scheda, gli altri sono sul lato componenti.

## Connettori

- **5J1 (ESP32)**, lato componenti con HDMI in basso, da sinistra: ESP_TX, ESP_RX, GND (piazzola quadrata). 5R2 e 5R3 sono 100 ohm in serie su TX e RX.
- **Wi-Fi 6J2 (BK7238)**, dalla piazzola quadrata: GND, TUYA_RX, TUYA_TX, 3V3. Sul retro anche CEN e GND.
- **5S1**: BOOT dell'ESP32 (GPIO 0), da premere prima di dare corrente.
- Il 3V3 non va mai collegato all'adattatore seriale.
- L'interruttore della box **non** toglie corrente al modulo Wi-Fi: staccare la spina 12 V.

## GPIO dell'ESP32, dal log originale

| Funzione | GPIO |
|---|---|
| HDMI (UART2, 115200) | TX 26, RX 25 |
| Reset HDMI | 22 |
| ADC R, G, B | 35, 32, 33 |
| HS, VS | 39, 34 |
| Authority (UART1) su 5J2 | TX 23, RX 19, LED 18 |
| SPI1 verso BK7238, 1 MHz | MISO 19, MOSI 27, SCLK 4, NCS 5 |

Le piste verso 5J2 non sono ancora state misurate.

## BK7238

- P24 abilita la striscia, attivo basso; P0 la pilota; P26 è il pulsante; P11 è TX1 per il log.
- P20 è l'ingresso microfono secondo matiserv: presenza sulla scheda da verificare.

## Striscia

- Originale: 28 zone (7 sinistra, 14 sopra, 7 destra), SM16703/WS2811.
- Montaggio, vista di fronte: parte in basso a destra, sale, va a sinistra, scende. Le due estremità girano sul lato basso.

### Uscita della striscia: connettore a forma di USB, ma con 12 V. Mai collegarci dispositivi USB

HDMI a sinistra e H4 a destra, contando **da destra**:

| Pin | Funzione | Misura del 28/12/2026 |
|---|---|---|
| 1 | GND | |
| 2 | dati | circa 5 V, 813 kHz, impulso lungo circa 0,9 µs, pausa circa 0,3 µs |
| 3 | consenso 12 V, attivo a massa | 1,13 V a vuoto |
| 4 | +12 V commutati | 0 V a vuoto; 12,07 V con pin 3 a GND tramite 100 ohm |

- Senza striscia, 0 V sul pin 4 è normale.
- Con pin 3 a massa il pin 4 resta a 12 V anche a luci OFF: P24 non toglie i 12 V su questa scheda.
- Striscia con alimentatore proprio: usare solo i pin 1 e 2, lasciando liberi 3 e 4.

## Firmware originale

ESP32: `A4E32MGS02_V2.6.26`, ESP-IDF v4.4.1, ricevitore HDMI `GS2002_V1.00.00.04`. Non risulta cifrato.

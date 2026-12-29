# Board notes

[Italiano](../scheda.md), with more detail on the ESP32 pins.

Taken from photos, the serial log and measurements of one box.

<img src="../immagini/scheda-en.webp" alt="Front of the board with labels: HK32C030C8T7, ESP32-D0WD-V3 and its flash, 5J1 serial header, 5S1 BOOT button, T1-U-HL Wi-Fi module with the BK7238, 12 V input, HDMI ports, GSV2002, LED strip output, 6J2 serial header">

*Front side, joined from four microscope photos. The lower right edge was outside the shots, so 6J2 is only partly visible. The module's serial number and QR code are covered.*

**The LED strip output has the shape of a USB port but carries 12 V: never plug a computer, phone or USB stick into it.** Its four contacts, left to right in this photo: switched +12 V, 12 V enable, data, GND. Details are [below](#strip).

- PCB `A4E32MGS02KR_V5`, dated 2022-08-21
- ESP32-D0WD-V3 with 4 MB flash
- BK7238 on a T1-U-HL Wi-Fi module, Puya P25Q16HBK 2 MB flash
- GSV2002 HDMI chip, MX9291 converter, HK32C030C8T7 HDMI microcontroller
- Supply: 12 V, 1.5 A

## Chips up close

<img src="../immagini/chip-en.webp" width="800" alt="Close-ups of six chips: ESP32-D0WD-V3, T1-U-HL module with the BK7238, GSV2002, MX9291, HK32C030C8T7 and the 25VQ32BSIG flash">

The MX9291 is on the back of the board; the others are on the front.

## Headers

- **5J1 (ESP32)**, component side with HDMI at the bottom, left to right: ESP_TX, ESP_RX, GND (square pad).
- **Wi-Fi 6J2 (BK7238)**, starting from the square pad: GND, TUYA_RX, TUYA_TX, 3V3. CEN and GND are also on the back.
- **5S1**: ESP32 BOOT button. Press it before applying power.
- Never connect 3V3 to the serial adapter.
- The box switch does **not** cut power to the Wi-Fi module. Unplug the 12 V supply.

## Strip

The original strip has 28 zones (7 left, 14 top, 7 right), SM16703/WS2811 type.

**The strip output uses a USB-shaped connector, but it is not a USB port: it carries 12 V. Never plug a USB device into it.** With HDMI on the left and H4 on the right, counting **from the right**:

| Pin | Function | Measured |
|---|---|---|
| 1 | GND | |
| 2 | data | about 5 V, 813 kHz |
| 3 | 12 V enable, active when tied to ground | 1.13 V with nothing connected |
| 4 | switched +12 V | 0 V with nothing connected; 12.07 V with pin 3 to GND through 100 ohms |

- With no strip connected, 0 V on pin 4 is normal.
- For a strip with its own supply, use pins 1 and 2 only. Leave 3 and 4 unconnected.

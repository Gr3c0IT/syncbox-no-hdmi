# Test log

[Italiano](../prove.md)

As of 29 December 2026. All tests used one box, one TCL 55C7K, one Xbox Series X and one Fire Stick 4K Max.

## Passed on real hardware

| Test | Result |
|---|---|
| Backup of both chips, two reads each | identical |
| First BK7238 flash by cable | verified |
| First ESP32 v14.7 flash by cable | hash verified |
| BK7238 update over Wi-Fi | about 10 s, also from an iPhone |
| ESP32 update over Wi-Fi from a terminal | about 15 s |
| RGB firmware v0.9 on the box | installed and tested |
| Alexa with a real Echo | finds "Striscia" (strip) and controls it |
| BK7238 upload cut halfway | previous version kept |
| Xbox at 4K 120 Hz, plugged into the TV | about 60 updates/s, smooth and in time by eye |
| Strip turns on and off with the TV | confirmed |
| Full TV restart | strip resumes without a computer |
| Fire Stick with VLC | colors shown, app starts by itself |
| Black bars with Rakuten TV on the TCL | stable |
| Police lights in GTA VI | siren and slow red seen in play |

## Known limits

- **Protected video:** no colors. Prime Video menus work, protected movies do not.
- **Fire Stick:** needs its app, because the TCL cannot read that HDMI input (HDCP 2.2).
- **USB debugging** must stay on.
- **Variable refresh rate:** tested with a game that stayed close to 120 Hz.
- **Alexa, brightness from 2% to 9%:** in 0.9 and 0.9.1 it calls a profile instead of dimming the light. The next version removes this.
- **Delay between picture and lights:** judged by eye, never measured.

## Not tested yet

- other TVs and processors;
- what is new in v0.9.1 on the box: firmware type warning and configurable number of LEDs;
- profiles on the box;
- ESP32 update from the `/aggiorna` page;
- full restore of the factory firmware;
- explosions and flashes, tuned on a single explosion so far;
- Fire Stick app 1.4 with a letterboxed movie;
- game effects of TCL app 1.8 with the console: the HDMI input filter has been checked on a computer only;
- set-top boxes, YouTube HDR, Netflix and DAZN on the TV;
- the RGBW strip.

Automated tests are `tv/prova.py` and `tv/prova_effetti.py`. They need Linux, Python 3, `gcc` and Java.

# Test log

[Italiano](../it/test-log.md)

As of 1 January 2027. All tests used one box, one TCL 55C7K, one Xbox Series X and one Fire Stick 4K Max.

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
| Firmware v0.10.0: Prime Video movie with the Colori LED app open, switch to the Xbox and back | the box changes source by itself |
| Firmware v0.10.1: turning on from Alexa with the TV off, then back to Ambilight | working |
| Firmware v0.10.0: password, power cycle, Alexa, profiles, zone map, turning off with the TV | working |
| Fire Stick in the box's HDMI input, firmware v0.9.3, Prime Video movie at 4K60, no app | colors shown, about 60 updates/s |
| Black bars with Rakuten TV on the TCL | stable |
| [Universal Ambient Light](https://github.com/vasmarfas/universal-ambient-light) 2.7.0 on the TCL sending to the box, YouTube and Xbox | 28-31 updates/s; 20 s on a still picture without losing the source |
| TCL app updated from 1.9 to 1.9.1 | settings and authorization kept; sender restarted by the app in 12 s after being stopped, 60 updates/s |
| TCL app 1.10, dark scene buttons | value changed on the box and applied in about 3 s; the average color changes |
| TCL app 1.10, sender stopped on purpose | restarted by the app in 13 s, 60 updates/s |
| Fire Stick app 1.6, dark scene buttons with a dark video in VLC | brighter at +2, darker at -2, back to the same color at 0 |
| Police lights in GTA VI | siren and slow red seen in play |

## Known limits

- **Protected video read by the TV or the app:** no colors. Prime Video menus work, protected movies do not.
- **Fire Stick:** the TCL cannot read that HDMI input (HDCP 2.2), so it needs its app or a place in the [box's HDMI input](fire-stick.md#two-ways-to-connect-it).
- **USB debugging** must stay on.
- **Variable refresh rate:** tested with a game that stayed close to 120 Hz.
- **Delay between picture and lights:** judged by eye, never measured.

## Not tested yet

- other TVs and processors;
- v0.10.1 timings on the box, measured on a computer only;
- first flash by cable of the ready-made 0.10.1 file (the same format was used with v0.1);
- password reset from the button, English pages on the box, Alexa brightness from 1%, firmware type warning and a number of LEDs other than 28;
- ESP32 update from the `/aggiorna` page;
- full restore of the factory firmware;
- explosions and flashes, tuned on a single explosion so far;
- Fire Stick app 1.5 with a letterboxed movie;
- game effects of TCL app 1.9 with the console: the HDMI input filter has been checked on a computer only;
- other sources and apps through the box's HDMI input, including Netflix and DAZN;
- set-top boxes, YouTube HDR, Netflix and DAZN on the TV;
- Universal Ambient Light with Smoothing on: in a computer test a still picture could turn the strip off;
- dark scene buttons of the apps: judged by eye with a movie, with the Xbox and at the ends of their range;
- full restart of the TV and Fire Stick with apps 1.10 and 1.6;
- the RGBW strip;
- the [RGBW mod](rgbw-mod.md): fitted and powered without strips (12.11 V on the +12 V line); still to do are the voltage on the data wire, the original strip after the mod, the capacitor and a load test.

Automated tests are `tv/test_tvambi.py` and `tv/test_effects.py`. They need Linux, Python 3, `gcc` and Java.

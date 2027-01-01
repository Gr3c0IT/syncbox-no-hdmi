# Versions

[Italiano](../it/versions.md)

## BK7238 firmware

| Version | What is new | Status |
|---|---|---|
| 0.10.1 | with the TV off, Alexa, the home page and the button turn on a steady light; Ambilight comes back with the picture | RGB installed and tested on a real box |
| 0.10.0 | automatic choice between Wi-Fi colors and the box's HDMI input; first version with ready-made files | RGB installed and tested on a real box |
| 0.9.3 | no password in the firmware: you choose it on first start; a forgotten password can be reset from the button; the Alexa name can be changed on the home page | included in 0.10.0 |
| 0.9.2 | pages in Italian and English; Alexa sets brightness only, from 1% to 100%; configurable Alexa name | included in 0.10.0 |
| 0.9.1 | separate RGB and RGBW names, with a warning if you load the wrong one; configurable number of LEDs | included in 0.10.0; warning and number of LEDs tested on a computer only |
| 0.9 | Alexa with a single device, "Striscia" (strip) | installed and tested |
| 0.8 | Alexa on the local network; gamma and effects for the TV | tested on the box |
| 0.7 | profiles | included in 0.8 |
| 0.6 | home page in Italian, one style for all pages | included in 0.8 |
| 0.5 | strip off when no colors arrive | tested on the box |
| 0.4 | updates from the browser | tested on the box |
| 0.3 | zone map | tested on the box |
| 0.1 | vevsvevs base, with ESP32 updates over Wi-Fi | tested on the box |

Version 0.2 was a trial for the RGBW strip. It was never loaded on a box and `hdmi_syncbox_rgbw.yaml` now replaces it.

## TV and Fire Stick apps

| App | What is new | Status |
|---|---|---|
| TV 1.10 | buttons to brighten or darken dark scenes, for every source | tested live on the TCL 55C7K |
| Fire Stick 1.6 | the same buttons, for the Fire Stick colors only | tested live on a Fire Stick 4K Max with VLC |
| TV 1.9.1 | license texts inside the app | tested live |

## Starting profiles

| Profile | Brightness | Smoothness | Color intensity |
|---|---|---|---|
| Gioco (game) | 100% | 20 ms | 1.6 |
| Cinema | 60% | 150 ms | 1.2 |
| Calcio (football) | 90% | 80 ms | 1.8 |
| Notte (night) | 25% | 300 ms | 1.1 |

There is also **Personale** (custom), created from the settings in use. You can have up to 8 profiles.

## Alexa

The box appears to an Echo as a Philips Hue bridge. Turning on "Striscia" switches to Ambilight. A real Echo finds the device and controls it.

Percentages set the brightness only. Profiles are chosen on the box page.

## For other programs on the network

| Request | Use |
|---|---|
| UDP 5568 | colors: 3 bytes per zone, BRG order, 84 bytes with 28 zones |
| `GET /map.json` | zone map |
| `GET /profiles.json` | list of profiles |
| `POST /profiles/apply` with `n=Cinema` | applies a profile; with `if_on=1`, only if the strip is on |
| `GET /tv.json` | gamma and effects for the TV |

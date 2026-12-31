# RGB and RGBW firmware, version 0.10.1

[Italiano](../it/rgbw.md)

Two separate firmware builds for the box's BK7238 module, from the same sources:

| File | Strip | Status |
|---|---|---|
| `hdmi_syncbox.yaml` (RGB) | the original one, 28 zones, powered by the box | v0.10.1 is installed and tested on a real box, Alexa included |
| `hdmi_syncbox_rgbw.yaml` (RGBW) | addressable SK6812 RGBW, one chip per LED | **experimental: never tested on a box or on an RGBW strip** |

Both have the same features. The RGBW build adds a "Striscia RGBW" group (use and brightness of the white LED, color order) and shows free memory.

The page shows "0.10.1 RGB" or "0.10.1 RGBW". If the file you pick on the update page is for the other type of strip, it is not selected, a warning appears and the button changes to "Switch to the RGBW firmware" (or RGB). Versions up to 0.9.0 do not have this check.

## Hardware warnings for the RGBW strip

These warnings are for a strip with a **separate supply** and an unmodified box. To use a single plug, see the [illustrated RGBW mod](rgbw-mod.md), which takes 12 V from the POWER jack through a fuse.

1. **Power supply.** The one that came with our box is 12 V 1.5 A (18 W), not enough for a long strip. Multiply meters by the seller's W/m and add at least 25%. Example: 2.6 m at 12 W/m is 31 W, so 12 V 5 A.
2. **Voltage.** It must match the strip. A 5 V strip connected to 12 V is destroyed.
3. **Direct power.** Connect the strip's positive and negative to the supply, never to the box output. Put a suitable fuse on the positive wire. If white turns yellowish at the far end, power that end too.
4. **Connection to the box.** Two wires only: pin 1 (GND) and pin 2 (data) of the LED output. Leave pin 3 (12 V enable) and pin 4 (12 V) unconnected. Strip, supply and box must share ground.
5. **The connector looks like USB but is not: it carries 12 V.** Never plug a computer, phone or charger into it.
6. **Data level.** On our box (board A4E32MGS02KR_V5) we measured about 5 V, which is enough. On other revisions, measure it: below 3.4 V you need a 74AHCT125 level shifter powered at 5 V; above 5.5 V do not connect the strip.
7. **One chip per LED.** On 12 V strips with one chip for every 3 LEDs, each group counts as one LED. 5-wire RGBW strips without chips do not work.
8. **First power-on** at low brightness. Check that strip, wires and supply stay cool.
9. **Do not swap the builds.** The RGBW firmware shows wrong colors on the original strip, and the other way round.

## Adapting it to another TV size

Choose the number of LEDs before building, in the first lines of the YAML file. The ready-made RGBW file is only for 41 left, 73 top and 41 right LEDs, 155 in total. For any other number you have to build it.

| Setting | Meaning | RGBW default |
|---|---|---|
| `strip_leds_left`, `_top`, `_right`, `_bottom` | LEDs per side, up to 128 per side and 256 in total; 0 at the bottom if there are none | 41, 73, 41, 0 |
| `strip_start_corner` | starting corner, facing the TV | `bottom_left` |
| `strip_direction` | `clockwise` or `counter_clockwise` | `clockwise` |
| `strip_color_order` | can also be changed on the page | `GRB` |

Without a bottom side, start from `bottom_left` going clockwise or `bottom_right` going counterclockwise. Fine-tune the corners later on the Map page, without rebuilding. If the total number of zones changes, the saved map is no longer valid and must be redone.

The same applies to an RGB strip with a number of zones other than 28, but you must also delete the `zone_map` block from `hdmi_syncbox.yaml`. If you forget, the configuration is reported as wrong.

Top speed of the RGBW strip: about 94 updates per second with 155 LEDs and 57 with 256. Above 245 LEDs it drops below the TV's 60. With more than 122 RGBW LEDs, in-between frames are not available.

## Page language

Italian and English, following the browser's language, with English for everything else. Change it from the menu at the top right of the home page; that browser remembers it.

To add a language, copy `web/languages/en.json` to `web/languages/<code>.json` (for example `fr.json`), translate the values and `_nome`, then run `python3 web/generate.py`, which lists any missing text, and rebuild. Paths start from `firmware/bk7238/`.

Profile names are data: change them on the page, or under `profiles` in the YAML file before building.

## Alexa

**With the TV off** the strip is dark and, after about 15 seconds without colors, it shows as off. "Turn on" gives a steady light in the last color you chose, warm white the first time. When the TV shows a picture, Ambilight comes back by itself. "Turn off" keeps it off until the next "turn on". The box page and the button work the same way. If a Fire Stick stays on in the box's HDMI input, the strip follows it instead. New in v0.10.1.

The box appears as a Philips Hue bridge with a single device, without accounts or skills: on and off, brightness from 1% to 100% and color. "Turn on" always goes back to Ambilight.

The default name is "Striscia" (strip). Change it on the Home page, under System, for example to "TV lights", then ask Alexa to discover devices again.

## TV program

No changes needed: it reads the map from the box and sends as many zones as the box has. The program accepts up to 400 zones, the box 256.

## What has been tested, on a computer only

- Builds: RGB 28 zones (flash 76.2%, RAM 24.1%), RGBW 155 zones (76.6%, 24.2%). The RGBW setup with 256 zones on four sides was built with 0.9.1.
- RGBW signal computed by the real code: no bit errors, pulses of 0.31/0.92 and 0.62/0.62 µs, within the datasheet limits.
- Configurations: 3 and 4 sides, clockwise and counterclockwise, and rejection of those over the limits.
- Alexa: every percentage from 1 to 100 changes only the brightness and no profile.
- Pages: all in Italian and English, RGB and RGBW home, map with 155 and 256 zones, firmware type warning, 12 simulated update scenarios.
- TV program: 465 and 768 bytes per packet, 60 per second, sides in the right order.

Still to test on hardware: real colors and white, signal quality on long strips, power draw and free memory in use.

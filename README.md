# Syncbox No HDMI: custom firmware + RGBW hardware mod

**TV-synced lights with nothing plugged into the HDMI box.**

Custom firmware and a TV-side sender for the **LSC Smart Connect HDMI Sync Box** sold by Action (3225765). The TV reads its own screen and sends the colors to the box over Wi-Fi. Consoles and players stay plugged into the TV.

**English** · [Italiano](README.it.md)

| Two projects for the same box | Status |
|---|---|
| **[Custom firmware](#install)**: the TV sends the colors over Wi-Fi, with a web page, profiles and Alexa | ✅ installed and tested with the original strip |
| **[RGBW hardware mod](docs/en/rgbw-mod.md)**: one plug and one cable for the box and an SK6812 RGBW strip, with labeled photos | 🧪 fitted and powered on, not tested with an RGBW strip yet |

You can use the firmware without the mod.

<!-- RIPRESA-VERA: when real footage exists, put docs/images/demo.gif here and move the simulation below -->
<img src="docs/images/simulation-en.webp" width="800" alt="Simulation, drawn and not filmed: the strip follows a sunset and a city, then shows police lights and a slow red pulse, then skips the black bars of a movie">

*Simulation, not real footage. The scenes are drawn; the 28 colors come from the same code that runs on the TV. [How it is made](docs/images/simulation/make.py).*

<img src="docs/images/diagram-en.svg" alt="Consoles and a Fire Stick connect to the TV, the TV sends colors to the box over Wi-Fi, the box drives the strip">

## Why

- **Your video signal skips the box.** Tested with an Xbox in 4K at 120 Hz, plugged straight into the TV.
- **Built-in TV apps work too**, as long as they allow screen reading. YouTube does.
- **No root** on the TV.
- **Dark scenes your way**: [brighten or darken them](docs/en/tv.md#settings) from the TV and Fire Stick apps.
- **Everything runs locally**: phone-friendly web page, light profiles, zone map and browser updates.

**When the TV reads the screen, protected video gives no colors.** If the TV or an app blocks screen reading, the strip gets nothing, and this project does not bypass that.

The box's own **HDMI input still works** too, as an option for a single source: see [Fire Stick](docs/en/fire-stick.md#two-ways-to-connect-it).

## Compatibility

| Device or source | Status |
|---|---|
| TCL 55C7K, Android 14 | ✅ works, the only TV tested |
| Other TCL TVs with the same MediaTek service | 👥 others read the screen on a 55C7L and a C6K with different programs; not tested with this one |
| Hisense, Sony, Xiaomi and other Google TVs on MediaTek | ❔ no proof with this program, probably needs porting |
| Samsung, LG, Roku, Vizio, Hisense VIDAA, non-MediaTek TVs | ❌ not with this program |
| Xbox Series X on the TV, 4K120 | ✅ about 60 color updates per second |
| YouTube and Rakuten TV on the TV | ✅ works |
| Fire Stick 4K Max with VLC | ✅ works through the optional Fire Stick app |
| Prime Video on a Fire Stick plugged into the TV | ⚠️ menus only, no colors in protected movies |
| Prime Video on a Fire Stick [plugged into the box](docs/en/fire-stick.md#two-ways-to-connect-it), 4K60 | ✅ about 60 updates per second, without the app |
| Netflix and DAZN on the TV | ❔ not tested |
| Alexa | ✅ a real Echo finds the "Striscia" (strip) device and controls it. You can [change its name](docs/en/rgbw.md#alexa) |
| RGBW strip | 🧪 experimental, never tested on a real strip |

The RGB firmware **v0.10.1**, the one in these sources, is installed and tested on a real box with the original strip. Its latest addition: Alexa, the box page and the button can turn the strip on while the TV is off. Since v0.9 it also adds automatic switching between Wi-Fi colors and HDMI, English pages, simpler Alexa brightness, a password you choose on first start, a configurable number of LEDs and a warning if you pick the firmware for the wrong strip. Not tried on the box yet: password reset from the button, a different number of LEDs and the wrong-strip warning. Full list: [test log](docs/en/test-log.md) and [versions](docs/en/versions.md).

**Being an Android TV is not enough.** See [which TVs can work](docs/en/compatibility.md) and run the read-only check before you buy or open anything.

## Control it from your phone

<img src="docs/images/home-en.png" width="300" alt="Box home page in English: power, profiles, brightness, smoothness and colors"> <img src="docs/images/map-en.png" width="300" alt="Strip map page in English: drag each zone to where it lights up">

Real pages, captured against a simulated box. They are in English and Italian and follow your browser's language; [other languages](docs/en/rgbw.md#page-language) are easy to add. The names of the starting profiles are in Italian and can be changed.

## Lights that react to the game

In **GTA VI**, the strip can follow the police: red and blue while they chase you, a slow red pulse while they search for you, normal colors once you get away. The program on the TV reads the wanted stars on screen, with no mods and nothing extra on the console. Explosions are supported too, but still experimental.

It uses hand-written rules tuned on recorded gameplay, not an AI model. The same idea could work for other games, or for football matches, with the strip celebrating a goal in the colors of the team that scored. Those are ideas for now, not features. [How it works and what has been tested](docs/en/game-effects.md).

**Warning:** these effects flash the lights. They are off by default; keep them off around photosensitive people.

## What you need

| Item | Required | Notes |
|---|---|---|
| LSC Sync Box **3225765**, board `A4E32MGS02KR_V5`, and its strip | yes | you open it and reflash both chips |
| Android TV that can read its screen | yes | tested on the **TCL 55C7K only** |
| USB debugging left on | yes | read [the risks](docs/en/tv.md#adb-port) first |
| **3.3 V** USB serial adapter and soldering iron | yes | for the backup and first flash |
| Amazon Fire Stick with the Colori LED app | no | only if you watch through one |
| SK6812 RGBW strip and a **separate 12 V supply** | no | only for the experimental RGBW firmware |

## Inside the box

<img src="docs/images/board-en.webp" width="800" alt="Front of the board with labels: HK32C030C8T7, ESP32-D0WD-V3 and its flash, 5J1 serial header, 5S1 BOOT button, T1-U-HL Wi-Fi module with the BK7238, 12 V input, HDMI ports, GSV2002, LED strip output, 6J2 serial header">

*Real board, joined from four microscope photos. The module's serial number and QR code are covered. Chip close-ups and pinouts are in the [board notes](docs/en/board.md).*

**The LED strip output has the shape of a USB port but carries 12 V: never plug a computer, phone or USB stick into it.** Its four contacts, left to right in this photo: switched +12 V, 12 V enable, data, GND.

## Two firmware builds

| | RGB | RGBW, **experimental** |
|---|---|---|
| File | `hdmi_syncbox.yaml` | `hdmi_syncbox_rgbw.yaml` |
| Strip | the original one, 28 zones | SK6812 RGBW, 12 V, 60 LEDs/m, 155 LEDs |
| Power | the box's own supply | **separate 12 V supply** for the strip, about 5 A (estimate for 2.6 m) |
| Status | v0.10.1 installed and tested on a real box | compiles, **never tested on a real strip** |

Both files are in `firmware/bk7238/`. They are not interchangeable. Read the [RGBW guide](docs/en/rgbw.md) before wiring anything: it covers the supply, the connector and other strip lengths.

### New: one plug for the box and the RGBW strip

[<img src="docs/images/rgbw-mod/inside-en.webp" width="640" alt="Back of the modified board with labels: ground to pad C, +12 V through a fuse to pad A, data through a 453 ohm resistor to pin 2">](docs/en/rgbw-mod.md)

A small hardware mod brings fused 12 V, ground and data out of the box on one cable, so the RGBW strip needs no supply of its own. The [step-by-step guide](docs/en/rgbw-mod.md) has labeled photos, a wiring diagram and every measurement. Status: fitted and powered on, **not tested with an RGBW strip yet**.

## Install

1. [Back up both chips](docs/en/backup.md). **Without a backup there is no way back to the factory firmware.**
2. Download the ready-made files from [Releases](https://github.com/Gr3c0IT/syncbox-no-hdmi/releases), or build your own, and [flash the box](docs/en/install.md).
3. [Set up the TV](docs/en/tv.md).
4. Align the strip at `http://BOX-IP/mappa`.
5. Optional: [install the Fire Stick app](docs/en/fire-stick.md).

Ready-made files contain no passwords: you choose your own on first start. Factory dumps are not provided: they belong to the manufacturer and hold data unique to each box.

## How it compares

This is not the first way to avoid HDMI pass-through:

| System | Sources go through the box | TV apps | Needs |
|---|---|---|---|
| HDMI sync boxes, such as [Govee AI Sync Box 2](https://us.govee.com/blogs/tv-lighting/how-to-setup-govee-ai-sync-box-2-to-tv) | yes | no | HDMI cables into the box |
| Camera kits, such as [Govee Backlight 3 Pro](https://9to5google.com/2026/11/13/govee-tv-backlight-3-pro-review/) | no | reads what is visible | a camera facing the screen |
| [Hue Sync TV app](https://www.philips-hue.com/en-gb/support/article/philips-hue-sync-guide/000020) | no | yes | certain recent Samsung and LG TVs, a Hue Bridge and Hue lights |
| [PicCap](https://repo.webosbrew.org/apps/org.webosbrew.piccap/) on LG | no | yes, except protected video | a rooted TV and a Hyperion or HyperHDR receiver |
| [Universal Ambient Light](https://github.com/vasmarfas/universal-ambient-light) | no | depends on the TV | a supported LED controller |
| [HyperionCapture](https://github.com/PatrikTheDev/HyperionCapture) | no | yes, protected apps not tested | a TCL 55C7L and a Hyperion or HyperHDR receiver |
| **This project** | **no** | **yes, except protected video** | a TCL 55C7K and this modified box |

What is specific here is the combination: an inexpensive HDMI box used without HDMI, fed by a non-rooted TCL TV, including consoles plugged into that TV. The vevsvevs firmware could already receive colors over the network. Reading HDMI inputs without root is not unique either: HyperionCapture does it on a TCL 55C7L, and [another project](https://github.com/fvnttm/xiaomi-tv-govee-ambilight) on a Xiaomi TV. Universal Ambient Light uses the same TCL library as this project.

## Credits and license

Made by **[Gr3c0IT](https://github.com/Gr3c0IT)** together with **Claude** by Anthropic.

Built on the work of **[matiserv](https://github.com/matiserv/action-hdmi-sync-box)**, **[vevsvevs](https://github.com/vevsvevs/action-hdmi-syncbox)** and **[Universal Ambient Light](https://github.com/vasmarfas/universal-ambient-light)** by vasmarfas, with the original MTK AIDL server by LorexIQ. Thanks also to **[Clean Your TV](https://github.com/Gathin23/cleanyourtv)** by Gathin23, used to clean up the TV we tested. Details in [credits](docs/en/credits.md).

[MIT](LICENSE), **except** `tv/tvambi.c` and any program containing it, including the TCL app. Those use code from Universal Ambient Light with [its author's permission](tv/licenses/UAL-permission-syncbox-no-hdmi.md), for noncommercial use only. [Full terms](docs/en/credits.md#universal-ambient-light).

Use at your own risk: opening the box probably voids the warranty and a mistake can brick it. The optional game effects flash the lights, so keep them off around photosensitive people. Independent project, not affiliated with Action, LSC, TCL, Amazon, Microsoft or any other brand mentioned.

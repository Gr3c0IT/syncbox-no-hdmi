# Credits and licenses

[Italiano](../it/credits.md)

| Project | What we use | License |
|---|---|---|
| [vevsvevs/action-hdmi-syncbox](https://github.com/vevsvevs/action-hdmi-syncbox), commit 2786fc5 | base of `firmware/bk7238/`, modified | [MIT](../../LICENSES/action-hdmi-syncbox-MIT.txt), (c) 2026 matiserv |
| [matiserv/action-hdmi-sync-box](https://github.com/matiserv/action-hdmi-sync-box), commit ff67443 | the original ESPHome component; the images and scripts in `firmware/esp32/`, unchanged; the ESP32 console ported to the Wi-Fi module; board research | [MIT](../../firmware/esp32/LICENSE), (c) 2026 matiserv |
| [vasmarfas/universal-ambient-light](https://github.com/vasmarfas/universal-ambient-light) | screen reading in `tv/tvambi.c`, see below | noncommercial use only, with [permission](../../tv/licenses/UAL-permission-syncbox-no-hdmi.md) |
| [Aymendje/s06-t1-3s-esphome](https://github.com/Aymendje/s06-t1-3s-esphome) | 256-byte write method in `tools/bk7238.py` | [MIT](../../LICENSES/s06-t1-3s-esphome-MIT.txt), (c) 2026 Aymen Djellal |
| [Espalexa](https://github.com/Aircoookie/Espalexa) | Hue protocol messages in `alexa_hue.h` | [MIT](../../LICENSES/Espalexa-MIT.txt), (c) 2017 Christian Schwinne |

## Universal Ambient Light

Screen reading in `tv/tvambi.c` is derived from **[Universal Ambient Light](https://github.com/vasmarfas/universal-ambient-light)**, (c) 2026 vasmarfas, and from the **original MTK AIDL server by LorexIQ** ([#73](https://github.com/vasmarfas/universal-ambient-light/pull/73)). The file was rewritten, but its `load_capture()` function closely follows `mtk_aidl_capture_server.c`: the recovered signature of `thal_capture_do_capture_window`, its parameters, the protected-source code, the binder thread startup and the reduced logging. Some lines are the same.

We started from commit 744921b, which predates [#82](https://github.com/vasmarfas/universal-ambient-light/pull/82): we do not use the changes from that pull request.

vasmarfas gave us permission to use, modify and distribute that code in this project for **noncommercial purposes** ([#83](https://github.com/vasmarfas/universal-ambient-light/issues/83)). It covers `tv/tvambi.c`, the compiled program and the TCL app. Recipients may download, copy, compile, install, run and modify them for personal, noncommercial use.

The full texts must stay with every copy, source or binary: [permission for this project](../../tv/licenses/UAL-permission-syncbox-no-hdmi.md), [original terms of the code we used](../../tv/licenses/UAL-legacy-LICENSE.txt), [current Universal Ambient Light license](../../tv/licenses/UAL-LICENSE.txt). `tv/tcl/build.sh` also puts them inside the APK.

Zones, map, black bars, effects and the Fire Stick app are our own code, under MIT.

## Clean Your TV

[Clean Your TV](https://github.com/Gathin23/cleanyourtv) by **Gathin23** ([official site](https://cleanyour.tv), MIT, (c) 2026 Gathin) removes bloatware and ads from Android TVs over ADB. We used it to clean up the TCL we tested, before this project, and its TV list helped us with [compatibility](compatibility.md).

It does not read screen colors and none of its code is here: **you do not need it** for the strip to work. Both projects use the same way in, USB debugging.

## Similar projects we consulted

[HyperionCapture](https://github.com/PatrikTheDev/HyperionCapture) by PatrikTheDev and [xiaomi-tv-govee-ambilight](https://github.com/fvnttm/xiaomi-tv-govee-ambilight) by fvnttm, both MIT, document screen reading on other MediaTek TVs. We cite them for compatibility and use none of their code.

## Build requirements, not included

[ESPHome](https://github.com/esphome/esphome) (C++ parts GPLv3, the rest MIT) and [LibreTiny](https://github.com/libretiny-eu/libretiny) (MIT). Anyone distributing a compiled BK7238 firmware must also follow ESPHome's GPLv3, including providing the source. The files in [Releases](https://github.com/Gr3c0IT/syncbox-no-hdmi/releases) therefore come with the exact build sources and the license texts. They also contain radio libraries from Beken, the chip maker, which are only available precompiled through LibreTiny and have no overall license.

The factory firmware belongs to the manufacturer and is not distributed here.

# Which TVs can work

[Italiano](../compatibilita.md) · As of 29 December 2026

**Android TV or Google TV is required, but it is not enough.** You need all of these:

1. USB debugging, which means Android TV or Google TV;
2. a MediaTek processor with the `vendor.mediatek.hardware.capture` service;
3. the `libthal_display.so` library, which [another project](https://github.com/PatrikTheDev/HyperionCapture/blob/main/docs/mediatek-tv/findings.md) describes as a TCL component;
4. firmware that lets USB debugging use the service.

The brand alone does not tell you enough. The model and firmware version matter.

## Tested by us

| TV | Result |
|---|---|
| **TCL 55C7K**, Android 14, firmware `UTT2.250416.001` AU02 | works without root, including an Xbox at 4K 120 Hz |

## Reported by others

They use the same processor or service **with other programs**. None of these has been tested with `tvambi`.

| TV | What they report | Source |
|---|---|---|
| TCL 55C7L, Android 14 | same service, no root, HDMI included | [HyperionCapture](https://github.com/PatrikTheDev/HyperionCapture/blob/main/docs/mediatek-tv/findings.md) |
| TCL C7K, Android 14 | same library, no root, with YouTube | [Universal Ambient Light](https://github.com/vasmarfas/universal-ambient-light) |
| TCL C6K, Android 14 | same library, but **with root** | [Universal Ambient Light, PR 73](https://github.com/vasmarfas/universal-ambient-light/pull/73) |
| Xiaomi TV S Pro Mini LED 65 (2026), Android 14 | no root, HDMI included, but through **a different service** (`IRender`): `tvambi` would need porting | [xiaomi-tv-govee-ambilight](https://github.com/fvnttm/xiaomi-tv-govee-ambilight) |

## Likely, to be checked

**TCL models with the same firmware as ours.** Clean Your TV lists `UTT2.250416.001` AU02 on [other TCL models](https://github.com/Gathin23/cleanyourtv/blob/main/examples/README.md) too, including the C6K, C7L, C745, C765, C845, C855, C89K, Q7C and Q7D Pro. That is a good sign, not proof. Note that the 55C7K also exists with Android 12, which we have not tested.

**TCL C8L.** The library [is reported to be there](https://github.com/vasmarfas/universal-ambient-light/issues/69), but we found no confirmation that capture works.

## Possible only after porting

Clean Your TV reports the same MediaTek platform, called `merak`, on some TVs from **Hisense** (65U7ESG, 65U86LUA), **Sony** (BRAVIA AE2), **Xiaomi** (TV A Pro 43), **JVC**, **Skyworth/Motorola**, **Impex**, **Challenger** and **Síragon**. We found no evidence of screen capture on these. They probably lack the library `tvambi` uses.

For Philips, Sharp and other brands with Google TV on MediaTek, we found no evidence either way.

## Ruled out for this program

- **Samsung** (Tizen), **LG** (webOS), **Roku**, **Vizio** and **Hisense with VIDAA**: they are not Android TVs. Samsung and LG have [other options](../../README.md#how-it-compares).
- Android TVs and boxes without a MediaTek processor, such as Amlogic or Realtek.
- Older MediaTek TVs with `libthal_capture.so`: they need root and a different program.

## Check your TV

Turn on USB debugging on the TV, then on your computer:

```bash
cd tv
./controlla_tv.sh TV-IP
```

The check is read-only: it installs, copies and changes nothing on the TV, and does not read the screen. The best result is **possible**. Only the [real test](tv.md#2-build-and-try-it) tells you whether it works.

The check itself has only been tested on a computer with simulated answers. If another model works, please report the brand, model, Android version and result, so this list grows with real data.

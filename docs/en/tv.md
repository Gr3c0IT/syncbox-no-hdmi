# Send colors from the TV

[Italiano](../it/tv.md)

`tvambi` reads the screen edges and sends them to the box over Wi-Fi. It runs through the TV's USB debugging, without root. **Tested only on a TCL 55C7K with Android 14.**

## 1. Check your TV

Turn on Developer options and USB debugging, accept the computer on the TV, then:

```bash
cd tv
./check_tv.sh TV-IP
```

This read-only check looks at the model, library and capture service. **Possible** does not mean it works: you still need step 2. Brands and models are in [compatibility](compatibility.md).

## 2. Build and try it

You need Android NDK r27c and a box already running this firmware:

```bash
cd tv
NDK=/path/to/android-ndk-r27c ./build.sh
TV=TV-IP ./tv.sh avvia      # start
TV=TV-IP ./tv.sh stato      # status
```

Expected: `attivo` (running) and about 60 fps. `tv.sh ferma` stops it and `tv.sh pulisci` removes its files from the TV. If the box is not found by name, add `BOX=BOX-IP`.

`zone-map.json` describes our own mounting and is used only until the box provides its map. Create yours at `http://BOX-IP/mappa`.

## 3. Start automatically

**Ready-made app:** download `led-colors-tv-1.10.apk` from [Releases](https://github.com/Gr3c0IT/syncbox-no-hdmi/releases), then:

```bash
adb connect TV-IP
adb -s TV-IP:5555 install -r led-colors-tv-1.10.apk
adb -s TV-IP:5555 shell appops set tv.fam.tcl AUTO_START allow
```

Open **Colori LED TV**, choose **Avvia** (start) and "Always allow" in the debugging prompt. The app finds the box by itself. If it does not, press **Ferma** (stop), type the box's IP address and start again. If you already installed an app signed with your own key, uninstall it first.

**Built by you:**

```bash
cd tv
export KEY_PASS=choose-a-password SDK_BT=/path/to/build-tools SDK_JAR=/path/to/android.jar
./firestick/build.sh          # also creates chiave.jks the first time
./tcl/build.sh
adb -s TV-IP:5555 install -r tcl/colori-led-tv.apk
adb -s TV-IP:5555 shell appops set tv.fam.tcl AUTO_START allow
```

Open the app on the TV and choose "Always allow" in the debugging prompt. Keep `chiave.jks` and its password: without them you must uninstall the apps to update them. **Never publish them.**

## HDMI inputs

On the TCL 55C7K, 10 is HDMI1, 11 is HDMI2 and 12 is HDMI3.

- `--fx-src 11`: game effects only with the console on HDMI2.
- `--bridge-src 12`: Fire Stick colors only from HDMI3. This is the default.

If your setup differs, change them in `tv.sh` and in `KeeperService.java`, where `--bridge-src` must be added to the options.

## Protected content

If the TV reports protected content, the program stops sending and tries again every half second. **It does not bypass the protection.** With no colors and no HDMI signal, the strip turns off.

## ADB port

On the TCL we tested, USB debugging opens port 5555 to the whole home network. Each new computer must be authorized, but the connection is not encrypted.

- Do not accept unexpected debugging prompts.
- Never forward port 5555 on your router.
- If you can, keep the TV on a separate network that still reaches the box and the Fire Stick.
- When you no longer need it, turn off USB debugging and revoke its authorizations.

## Settings

- **Dark scenes:** `GAMMA=0.4 ./tv.sh avvia` brightens them. The default is 0.5. With box firmware v0.8 or later, set it on the box page or in the Colori LED TV app.
  From app 1.10, **Più chiare** (brighter) and **Più scure** (darker) change the box's own "Dark scenes" value, from 0.30 to 1.00: lower means brighter shadows. It applies to every source, and choosing a profile replaces it.
- **Black bars** are removed after about 1 second, up to 20% at top and bottom and 14% at the sides.
- **Game effects** are turned on under "Game effects" on the box page. `--fx-demo polizia` shows the police lights without playing.

For GTA VI, the police effect reads the wanted stars: red and blue while you are chased, slow red while they search. Explosion detection is still unreliable. Details: [game effects](game-effects.md).

**Warning:** these effects flash the lights. Do not use them around photosensitive people.

## Another app: Universal Ambient Light

The box also accepts colors from [Universal Ambient Light](https://github.com/vasmarfas/universal-ambient-light) by vasmarfas. We tested version 2.7.0 on the TCL 55C7K, with YouTube and an Xbox. Stop Colori LED TV first, then set:

| Setting | Value |
|---|---|
| Output | raw UDP, the box's IP address, port 5568 |
| Color order | BRG |
| LEDs | left 7, top 14, right 7, bottom none |
| Start corner and direction | as your strip is mounted; on ours, bottom right and counterclockwise, seen from the front |
| Smoothing | off |
| Capture | MTK, over ADB |

It sent about 30 updates per second. It does not use the box's zone map, and dark games looked dimmer than with our app.

## License

`tvambi.c`, and therefore `tvambi-arm` and the TCL app that contains it, contain code from Universal Ambient Light, used with its author's permission and for noncommercial purposes only. The texts in [tv/licenses/](../../tv/licenses/UAL-permission-syncbox-no-hdmi.md) must stay with every copy: see [credits](credits.md#universal-ambient-light).

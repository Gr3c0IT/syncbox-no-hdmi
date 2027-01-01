# Fire Stick app, optional

[Italiano](../it/fire-stick.md)

## Two ways to connect it

| | Fire Stick into the TV, with the app | Fire Stick into the box, without the app |
|---|---|---|
| Wiring | straight into the TV | into the box's HDMI input, box output to the TV |
| What reads the colors | the app on the Fire Stick | the box, as it does from the factory |
| Protected movies | no colors | Prime Video at 4K60: colors shown, about 60 updates per second |
| Tested with | VLC | Prime Video only, not Netflix or DAZN |

With the Fire Stick plugged into the box you do not need the app: during a protected movie it sends black. From v0.10.0 you can leave it open, because the box switches to HDMI by itself (tested with Prime Video). With earlier versions, stop it and turn off its automatic start. Other sources, such as a console, stay plugged into the TV.

**In short:** protected video gives no colors through the Fire Stick app; connect the Fire Stick to the box's HDMI input to get them.

Switching is automatic, with nothing to set:

| What arrives | What the box does |
|---|---|
| colors over Wi-Fi | follows them |
| nothing more over Wi-Fi | uses HDMI after about 1 second |
| black over Wi-Fi, after the two pictures matched (from v0.10.0) | uses HDMI after about 1.5 seconds |
| black over Wi-Fi, after the two pictures differed, as with a console (from v0.10.0) | stays black; after 20 seconds of black it uses HDMI, if the picture there is moving |
| colors over Wi-Fi again | goes back to them at once |

Limits: if the TV stops sending while the Fire Stick is on, the strip shows the Fire Stick's colors even if you are watching something else. When you switch to a console that starts with a black screen, they can appear for a moment.

The rest of this page covers the first way.

## The app

The TCL cannot read that HDMI input because it is protected with HDCP 2.2. The app reads the screen from inside the Fire Stick with Android's standard screen capture and sends the colors to the TV, which passes them to the box.

**Tested on a Fire Stick 4K Max with Fire OS 8 and VLC.** Apps that forbid capture, such as Netflix, Prime Video and DAZN, give no colors during videos: the protection is not bypassed. It does not run on Vega OS.

With the ready-made TCL app the Fire Stick must be on **HDMI3**, because the input is fixed in the program, and `tvambi` must be running on the TV. For another input, see [HDMI inputs](tv.md#hdmi-inputs).

**Ready-made app:** download `led-colors-firestick-1.6.apk` from [Releases](https://github.com/Gr3c0IT/syncbox-no-hdmi/releases), skip the first three commands and install that file.

```bash
cd tv/firestick
export KEY_PASS=choose-a-password SDK_BT=/path/to/build-tools SDK_JAR=/path/to/android.jar
./build.sh
adb connect FIRE-STICK-IP
adb -s FIRE-STICK-IP:5555 install -r colori-led.apk
```

Open **Colori LED**, enter the TV's address, choose **Avvia** (start) and accept screen capture.

To start it automatically, run this once:

```bash
adb -s FIRE-STICK-IP:5555 shell appops set tv.fam.stick SYSTEM_ALERT_WINDOW allow
adb -s FIRE-STICK-IP:5555 shell appops set tv.fam.stick PROJECT_MEDIA allow
```

## Dark scenes

From app 1.6, **Più chiare** (brighter) and **Più scure** (darker) adjust dark scenes for the Fire Stick only, from -4 to +4 compared with the TV. At 0, shown as "come la TV" (same as the TV), nothing is changed. It works at once, even while the app is sending.

It has an effect only with the Fire Stick plugged into the TV and the app running. Through the box's HDMI input the box reads the colors by itself. To change every source, use the [TV app or the box page](tv.md#settings).

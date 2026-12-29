# Fire Stick app, optional

[Italiano](../../tv/firestick/README.md)

You need this only if you use a Fire Stick. The TCL cannot read that HDMI input because it is protected with HDCP 2.2. The app reads the screen from inside the Fire Stick with Android's standard screen capture and sends the colors to the TV, which passes them to the box.

**Tested on a Fire Stick 4K Max with Fire OS 8 and VLC.** Apps that forbid capture, such as Netflix, Prime Video and DAZN, give no colors during videos: the protection is not bypassed. It does not run on Vega OS.

The Fire Stick must be on HDMI3 and `tvambi` must be running on the TV. For another input, see [HDMI inputs](tv.md#hdmi-inputs).

```bash
cd tv/firestick
export KEY_PASS=choose-a-password SDK_BT=/path/to/build-tools SDK_JAR=/path/to/android.jar
./compila.sh
adb connect FIRE-STICK-IP
adb -s FIRE-STICK-IP:5555 install -r colori-led.apk
```

Open **Colori LED**, enter the TV's address, choose **Avvia** (start) and accept screen capture.

To start it automatically, run this once:

```bash
adb -s FIRE-STICK-IP:5555 shell appops set tv.fam.stick SYSTEM_ALERT_WINDOW allow
adb -s FIRE-STICK-IP:5555 shell appops set tv.fam.stick PROJECT_MEDIA allow
```

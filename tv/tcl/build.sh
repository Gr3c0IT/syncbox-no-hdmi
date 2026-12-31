#!/bin/bash
# Compila l'app per il TCL, con dentro tvambi-arm e zone-map.json. Uso: KEY_PASS=password-della-chiave SDK_BT=/percorso/build-tools SDK_JAR=/percorso/android.jar ./build.sh
set -eu
cd "$(dirname "$0")"; B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
KEY=../firestick/chiave.jks
[ -f $KEY ] || { echo "manca $KEY: compila prima l'app della Fire Stick"; exit 1; }
mkdir -p "$B/assets"; cp "${PROGRAMMA:-../tvambi-arm}" "$B/assets/tvambi"; cp ../zone-map.json "$B/assets/"; mkdir "$B/assets/licenses"; cp ../licenses/UAL-* "$B/assets/licenses/" # obbligatori: permesso e licenze di Universal Ambient Light
"$SDK_BT/aapt2" compile --dir res -o "$B/res.zip"
"$SDK_BT/aapt2" link -I "$SDK_JAR" --manifest AndroidManifest.xml -A "$B/assets" -o "$B/a.apk" "$B/res.zip"
javac -Xlint:all,-options,-deprecation -Werror -source 8 -target 8 -bootclasspath "$SDK_JAR:$SDK_BT/core-lambda-stubs.jar" -d "$B/c" src/tv/fam/tcl/*.java
"$SDK_BT/d8" --release --min-api 28 --lib "$SDK_JAR" --output "$B" $(find "$B/c" -name '*.class')
(cd "$B" && zip -q a.apk classes.dex)
"$SDK_BT/zipalign" -f 4 "$B/a.apk" "$B/b.apk"
"$SDK_BT/apksigner" sign --ks $KEY --ks-pass env:KEY_PASS --out colori-led-tv.apk "$B/b.apk"; rm -f colori-led-tv.apk.idsig
"$SDK_BT/apksigner" verify --verbose colori-led-tv.apk | head -4; ls -l colori-led-tv.apk; sha256sum colori-led-tv.apk

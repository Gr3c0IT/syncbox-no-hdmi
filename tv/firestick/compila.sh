#!/bin/bash
# Compila l'app. Uso: KEY_PASS=password-della-chiave SDK_BT=/percorso/build-tools SDK_JAR=/percorso/android.jar ./compila.sh
set -eu
cd "$(dirname "$0")"; B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
KEY=chiave.jks   # chiave locale di prova: conservarla, o l'app andrà disinstallata per aggiornarla
[ -f $KEY ] || (umask 077; keytool -genkeypair -keystore $KEY -storepass:env KEY_PASS -alias led -keyalg RSA -keysize 2048 -validity 10000 -dname CN=ColoriLED 2>/dev/null)
"$SDK_BT/aapt2" compile --dir res -o "$B/res.zip"
"$SDK_BT/aapt2" link -I "$SDK_JAR" --manifest AndroidManifest.xml -o "$B/a.apk" "$B/res.zip"
javac -Xlint:all,-options,-deprecation -Werror -source 8 -target 8 -bootclasspath "$SDK_JAR:$SDK_BT/core-lambda-stubs.jar" -d "$B/c" src/tv/fam/stick/*.java
"$SDK_BT/d8" --release --min-api 22 --lib "$SDK_JAR" --output "$B" $(find "$B/c" -name '*.class')
(cd "$B" && zip -q a.apk classes.dex)
"$SDK_BT/zipalign" -f 4 "$B/a.apk" "$B/b.apk"
"$SDK_BT/apksigner" sign --ks $KEY --ks-pass env:KEY_PASS --out colori-led.apk "$B/b.apk"; rm -f colori-led.apk.idsig
"$SDK_BT/apksigner" verify --verbose colori-led.apk | head -4; ls -l colori-led.apk; sha256sum colori-led.apk

#!/bin/bash
# Colori dal TCL alla Sync Box. Uso: tv.sh avvia|stato|ferma|pulisci|box
# Indirizzi modificabili: TV=192.168.1.50 BOX=hdmi-syncbox.local; opzioni di tvambi: OPZ
# Scene scure: GAMMA=0.5 (piu' basso = piu' luce, 1 = come prima), es. GAMMA=0.4 ./tv.sh avvia
set -u
cd "$(dirname "$(readlink -f "$0")")"
TV=${TV:-192.168.1.50}; BOX=${BOX:-hdmi-syncbox.local}; OPZ=${OPZ:---map zone-map.json --map-box --gamma ${GAMMA:-0.5} --bridge-port 5569 --bars --fx-src 11}
P=/data/local/tmp; A=(adb -s "$TV:5555")
ip_box() { getent ahostsv4 "$BOX" | awk '{print $1; exit}'; }
collega() { adb connect "$TV:5555" >/dev/null; sleep 1; "${A[@]}" get-state >/dev/null 2>&1 || { echo "TV non raggiungibile: Debug USB acceso e autorizzato?"; exit 1; }; }
ferma() { "${A[@]}" shell 'p=$(pidof tvambi); [ -n "$p" ] && kill $p; i=0; while pidof tvambi >/dev/null && [ $i -lt 20 ]; do sleep 0.1; i=$((i+1)); done; pidof tvambi >/dev/null && echo "ancora attivo" || echo "fermo"'; }
stato_box() { # legge il primo stato pubblicato dalla pagina della box
  timeout 4 curl -sN "http://$1/events" | grep -aoE '"id":"(text_sensor/Ambilight source|text_sensor/HDMI input|light/TV Backlight)".*' |
    sed -E 's/^"id":"([^"]*)".*"value":"([^"]*)".*/\1: \2/' | sort -u; }
case "${1:-}" in
  avvia)
    B=$(ip_box); [ -n "$B" ] || { echo "box non trovata: $BOX"; exit 1; }
    collega; ferma >/dev/null
    "${A[@]}" push tvambi-arm $P/tvambi >/dev/null && "${A[@]}" push zone-map.json $P/zone-map.json >/dev/null && "${A[@]}" shell "chmod 755 $P/tvambi; cd $P; LD_LIBRARY_PATH=/vendor/lib:/system/lib setsid nohup ./tvambi --host $B $OPZ </dev/null >tvambi.log 2>&1 &"
    sleep 7; "${A[@]}" shell "pidof tvambi >/dev/null && echo attivo || echo NON attivo; tail -3 $P/tvambi.log"; stato_box "$B" ;;
  stato) collega; "${A[@]}" shell "pidof tvambi >/dev/null && echo attivo || echo fermo; tail -${2:-5} $P/tvambi.log 2>/dev/null"; stato_box "$(ip_box)" ;;
  ferma) collega; ferma ;;
  pulisci) collega; ferma; "${A[@]}" shell "rm -f $P/tvambi $P/tvambi.log $P/zone-map.json; ls -A $P" ;;
  box) stato_box "$(ip_box)" ;;
  *) sed -n 2,3p "$0"; exit 2 ;;
esac

#!/bin/sh
# SPDX-License-Identifier: MIT
# Controllo in sola lettura / read-only check: ./controlla_tv.sh IP-TV
# Sulla TV non installa, non copia e non modifica nulla. Non legge lo schermo.
# Nothing is installed, copied or changed on the TV. It does not read the screen.
# Uscita / exit code: 0 possibile, 1 non adatta cosi' com'e', 2 controllo non riuscito.

case "${LANG_TV:-${LANG:-}}" in it*) L=it ;; *) L=en ;; esac
di() { if [ "$L" = it ]; then printf '%s\n' "$1"; else printf '%s\n' "$2"; fi; }

[ $# -eq 1 ] || { di "Uso: $0 IP-TV" "Usage: $0 TV-IP"; exit 2; }
command -v adb >/dev/null 2>&1 || { di "Manca adb sul PC." "adb is not installed on this computer."; exit 2; }
case "$1" in *:*) TV=$1 ;; *) TV=$1:5555 ;; esac

adb connect "$TV" >/dev/null 2>&1
if [ "$(adb -s "$TV" get-state 2>/dev/null | tr -d '\r')" != device ]; then
    di "TV non raggiungibile o PC non autorizzato: accendere il Debug USB e accettare la finestra sulla TV." \
       "TV unreachable or computer not authorized: turn on USB debugging and accept the prompt on the TV."
    exit 2
fi

DATI=$(adb -s "$TV" shell '
S=vendor.mediatek.hardware.capture.ICapture/default
echo "marca=$(getprop ro.product.brand)"
echo "modello=$(getprop ro.product.model)"
echo "android=$(getprop ro.build.version.release)"
echo "piattaforma=$(getprop ro.board.platform)"
echo "hardware=$(getprop ro.hardware)"
for d in /vendor/lib /system/lib /system_ext/lib; do
  [ -e $d/libthal_display.so ] && echo "display=$d/libthal_display.so"
  [ -e $d/libthal_capture.so ] && echo "vecchia=$d/libthal_capture.so"
done
service check $S 2>/dev/null | grep -q ": found" && echo servizio=si
service call $S 16777215 2>/dev/null | grep -q "Parcel(00000000" && echo risponde=si
service list 2>/dev/null | grep -q "vendor.mediatek.hardware.render.IRender" && echo render=si
echo fine=si
' 2>/dev/null </dev/null | tr -d '\r')

val() { printf '%s\n' "$DATI" | sed -n "s/^$1=//p" | head -n 1; }
if [ "$(val fine)" != si ]; then
    di "Controllo interrotto: riprovare." "The check was interrupted: try again."
    exit 2
fi
sn() { if [ -n "$1" ]; then di "si" "yes"; else echo "no"; fi; }

di "TV:                      $(val marca) $(val modello), Android $(val android)" \
   "TV:                      $(val marca) $(val modello), Android $(val android)"
di "Piattaforma:             $(val piattaforma) / $(val hardware)" \
   "Platform:                $(val piattaforma) / $(val hardware)"
di "libthal_display.so:      $(sn "$(val display)")" "libthal_display.so:      $(sn "$(val display)")"
di "Servizio di cattura:     $(sn "$(val servizio)")" "Capture service:         $(sn "$(val servizio)")"
di "Risponde al Debug USB:   $(sn "$(val risponde)")" "Answers USB debugging:   $(sn "$(val risponde)")"
echo

if [ -n "$(val display)" ] && [ -n "$(val servizio)" ] && [ -n "$(val risponde)" ]; then
    di "POSSIBILE: ci sono i pezzi usati da tvambi. Non basta per dire che funziona: serve la prova vera." \
       "POSSIBLE: the parts tvambi uses are there. This does not prove it works: run the real test."
    exit 0
fi
if { [ -z "$(val display)" ] && [ -n "$(val risponde)" ]; } || [ -n "$(val render)" ]; then
    di "NON ADATTA COSI' COM'E': c'e' un servizio MediaTek che altri progetti usano, ma tvambi andrebbe adattato." \
       "NOT SUITABLE AS IS: a MediaTek service used by other projects is there, but tvambi would need porting."
elif [ -n "$(val display)" ]; then
    di "NON ADATTA: la libreria c'e', ma il servizio di cattura manca o e' chiuso al Debug USB." \
       "NOT SUITABLE: the library is there, but the capture service is missing or closed to USB debugging."
elif [ -n "$(val vecchia)" ]; then
    di "NON ADATTA: c'e' il vecchio servizio MediaTek, che richiede il root e un altro programma." \
       "NOT SUITABLE: this is the older MediaTek service, which needs root and a different program."
else
    di "NON ADATTA: manca il servizio usato da tvambi." \
       "NOT SUITABLE: the service tvambi uses is missing."
fi
exit 1

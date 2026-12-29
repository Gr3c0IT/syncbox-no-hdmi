# Colori LED per la Fire Stick, facoltativa

Serve solo se si usa una Fire Stick. Il TCL non può leggere il suo ingresso HDMI, protetto con HDCP 2.2. L'app legge lo schermo dall'interno con la normale cattura di Android e manda i colori alla TV, che li passa alla box.

**Provata su Fire Stick 4K Max con Fire OS 8 e VLC.** Le app che vietano la cattura, come Netflix, Prime Video e DAZN, restano senza colori durante i video: la protezione non viene aggirata. Non funziona su Vega OS.

## Installare

La Fire Stick deve essere su HDMI3 e `tvambi` attivo sulla TV; per un altro ingresso vedi [Ingressi HDMI](../README.md#ingressi-hdmi).

```bash
export KEY_PASS=password-scelta-da-voi SDK_BT=/percorso/build-tools SDK_JAR=/percorso/android.jar
./compila.sh
adb connect IP-FIRE-STICK
adb -s IP-FIRE-STICK:5555 install -r colori-led.apk
```

Aprire **Colori LED**, inserire l'indirizzo della TV, scegliere **Avvia** e accettare la cattura.

Per l'avvio automatico, una sola volta:

```bash
adb -s IP-FIRE-STICK:5555 shell appops set tv.fam.stick SYSTEM_ALERT_WINDOW allow
adb -s IP-FIRE-STICK:5555 shell appops set tv.fam.stick PROJECT_MEDIA allow
```

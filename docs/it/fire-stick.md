# Colori LED per la Fire Stick, facoltativa

[English](../en/fire-stick.md)

## Due modi di collegarla

| | Fire Stick alla TV, con l'app | Fire Stick alla box, senza app |
|---|---|---|
| Collegamento | direttamente alla TV | ingresso HDMI della box, uscita della box verso la TV |
| Chi legge i colori | l'app sulla Fire Stick | la box, come fa di fabbrica |
| Film protetti | nessun colore | Prime Video in 4K60: colori presenti, circa 60 al secondo |
| Provato | VLC | solo Prime Video; Netflix e DAZN non provato ancora |

Con la Fire Stick collegata alla box l'app non serve: con un film protetto manda nero. Dalla v0.10.0 può restare aperta, perché la box passa da sola all'HDMI (provato con Prime Video). Con le versioni precedenti va fermata, spegnendo anche il suo avvio automatico. Le altre sorgenti, come la console, restano collegate alla TV.

**In breve:** con l'app i film protetti non danno colori; per averli si collega la Fire Stick all'ingresso HDMI della box.

Il passaggio è automatico e non ha impostazioni:

| Che cosa arriva | Che cosa fa la box |
|---|---|
| colori via Wi-Fi | segue quelli |
| più niente via Wi-Fi | dopo circa 1 secondo usa l'HDMI |
| nero via Wi-Fi, e prima le due immagini coincidevano (dalla v0.10.0) | dopo circa 1,5 secondi usa l'HDMI |
| nero via Wi-Fi, e prima le due immagini erano diverse, come con una console (dalla v0.10.0) | resta nera; dopo 20 secondi di nero usa l'HDMI, se lì l'immagine si muove |
| di nuovo colori via Wi-Fi | torna subito a quelli |

Limiti: se la TV smette di inviare mentre la Fire Stick è accesa, la striscia mostra i colori della Fire Stick, anche se si sta guardando altro. Passando a una console che parte con uno schermo nero, possono comparire per un momento.

Il resto di questa pagina riguarda il primo modo.

## L'app

Il TCL non può leggere il suo ingresso HDMI, protetto con HDCP 2.2. L'app legge lo schermo dall'interno con la normale cattura di Android e manda i colori alla TV, che li passa alla box.

**Provata su Fire Stick 4K Max con Fire OS 8 e VLC.** Le app che vietano la cattura, come Netflix, Prime Video e DAZN, restano senza colori durante i video: la protezione non viene aggirata. Non funziona su Vega OS.

## Installare

Con l'app TCL già pronta la Fire Stick deve essere su **HDMI3**, perché l'ingresso è fisso nel programma, e `tvambi` attivo sulla TV; per un altro ingresso vedi [Ingressi HDMI](tv.md#ingressi-hdmi).

**App già pronta:** scaricare `led-colors-firestick-1.6.apk` dalle [release](https://github.com/Gr3c0IT/syncbox-no-hdmi/releases), saltare i primi tre comandi e installare quel file.

```bash
cd tv/firestick
export KEY_PASS=password-scelta-da-voi SDK_BT=/percorso/build-tools SDK_JAR=/percorso/android.jar
./build.sh
adb connect IP-FIRE-STICK
adb -s IP-FIRE-STICK:5555 install -r colori-led.apk
```

Aprire **Colori LED**, inserire l'indirizzo della TV, scegliere **Avvia** e accettare la cattura.

Per l'avvio automatico, una sola volta:

```bash
adb -s IP-FIRE-STICK:5555 shell appops set tv.fam.stick SYSTEM_ALERT_WINDOW allow
adb -s IP-FIRE-STICK:5555 shell appops set tv.fam.stick PROJECT_MEDIA allow
```

## Scene scure

Dalla versione 1.6 dell'app, **Più chiare** e **Più scure** regolano le scene scure solo per la Fire Stick, da -4 a +4 rispetto alla TV. Con 0, cioè "come la TV", non cambia niente. Ha effetto subito, anche mentre l'app sta inviando.

Funziona solo con la Fire Stick collegata alla TV e l'app attiva: attraverso l'ingresso HDMI della box i colori li legge la box. Per cambiare tutte le sorgenti usare l'[app della TV o la pagina della box](tv.md#regolazioni).

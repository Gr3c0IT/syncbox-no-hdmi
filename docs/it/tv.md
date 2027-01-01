# Colori dalla TV alla Sync Box

[English](../en/tv.md)

`tvambi` legge i bordi dello schermo e li invia alla box via Wi-Fi. Gira dal Debug USB della TV, senza root. **Provato solo su TCL 55C7K con Android 14.**

| File | Uso |
|---|---|
| `tvambi.c` e file `.h` | programma per la TV |
| `check_tv.sh` | controllo in sola lettura della TV |
| `build.sh`, `tv.sh` | compilazione e avvio dal PC |
| `licenses/` | permesso e licenze di Universal Ambient Light, da tenere con `tvambi` |
| `tcl/` | app Colori LED TV: avvia `tvambi` quando si accende la TV |
| `firestick/` | app Colori LED per la Fire Stick, facoltativa |
| `receiver.py` | finta box sul PC, per provare la TV senza striscia |
| `test_tvambi.py`, `test_effects.py` | prove automatiche al PC |
| `record.py`, `replay.py` | registrazioni per mettere a punto gli effetti |

## 1. Controllare la propria TV

Attivare Opzioni sviluppatore e Debug USB, accettare il PC sulla TV, poi:

```bash
cd tv
./check_tv.sh IP-TV
```

Controlla in sola lettura modello, libreria e servizio di cattura. **Possibile** non vuol dire che funziona: serve la prova del punto 2. Marche e modelli in [compatibilità](compatibility.md).

## 2. Compilare e provare

Serve Android NDK r27c. Con la box già installata:

```bash
cd tv
NDK=/percorso/android-ndk-r27c ./build.sh
TV=IP-TV ./tv.sh avvia
TV=IP-TV ./tv.sh stato
```

Atteso: `attivo` e circa 60 fps. `tv.sh ferma` lo arresta, `tv.sh pulisci` toglie i file dalla TV. Se la box non si trova per nome, aggiungere `BOX=IP-BOX`.

`zone-map.json` descrive il nostro montaggio e vale solo finché la box non fornisce la sua: la mappa giusta si crea da `http://IP-BOX/mappa`.

## 3. Avvio automatico

**App già pronta:** scaricare `led-colors-tv-1.10.apk` dalle [release](https://github.com/Gr3c0IT/syncbox-no-hdmi/releases), poi:

```bash
adb connect IP-TV
adb -s IP-TV:5555 install -r led-colors-tv-1.10.apk
adb -s IP-TV:5555 shell appops set tv.fam.tcl AUTO_START allow
```

Poi aprire **Colori LED TV** e scegliere **Avvia**. Chi ha già un'app firmata con una propria chiave deve prima disinstallarla.

**Compilata da sé:**

```bash
cd tv
export KEY_PASS=password-scelta-da-voi SDK_BT=/percorso/build-tools SDK_JAR=/percorso/android.jar
./firestick/build.sh          # la prima volta crea anche chiave.jks
./tcl/build.sh
adb -s IP-TV:5555 install -r tcl/colori-led-tv.apk
adb -s IP-TV:5555 shell appops set tv.fam.tcl AUTO_START allow
```

L'app cerca da sola la box con il nome `hdmi-syncbox.local`. Se non la trova: **Ferma**, scrivere l'indirizzo IP della box, **Avvia**.

Aprire l'app sulla TV e accettare la finestra di debug con "Consenti sempre". Conservare `chiave.jks` e la password: senza, le app vanno disinstallate per aggiornarle. **Non pubblicarle.**

## Ingressi HDMI

I numeri sono quelli del TCL 55C7K: 10 = HDMI1, 11 = HDMI2, 12 = HDMI3.

- `--fx-src 11`: effetti per i giochi solo con la console su HDMI2.
- `--bridge-src 12`: colori della Fire Stick solo da HDMI3; è il valore predefinito.

Con collegamenti diversi cambiarli in `tv.sh` e in `KeeperService.java`, dove `--bridge-src` va aggiunto alle opzioni.

## Sorgenti protette

Se la TV dichiara protetto il contenuto, il programma smette di inviare e riprova ogni mezzo secondo. **Non aggira la protezione.** Senza colori e senza HDMI la striscia si spegne.

## Porta ADB

Sul TCL provato, il Debug USB apre la porta 5555 a tutta la rete di casa. Chiede di autorizzare ogni nuovo computer, ma il collegamento non è cifrato.

- Non accettare finestre di debug inattese.
- Non inoltrare mai la porta 5555 dal router.
- Se possibile, tenere la TV su una rete separata, lasciandola però comunicare con la box e la Fire Stick.
- Quando non serve più, spegnere il Debug USB e revocare le autorizzazioni.

## Regolazioni

- **Scene scure:** `GAMMA=0.4 ./tv.sh avvia` le schiarisce; il valore predefinito è 0,5. Con la box v0.8 o successiva si regola dalla sua pagina o dall'app Colori LED TV.
  Dalla versione 1.10 dell'app, **Più chiare** e **Più scure** cambiano il valore "Scene scure" della box, da 0,30 a 1,00: più è basso, più le ombre sono chiare. Vale per tutte le sorgenti e un cambio di profilo lo sostituisce.
- **Bande nere:** vengono tolte dopo circa 1 secondo, fino al 20 % sopra e sotto e al 14 % ai lati.
- **Effetti:** si accendono da "Effetti nei giochi" nella pagina della box. `--fx-demo polizia` li mostra senza giocare.

## Effetti per GTA VI

- **Polizia:** legge le stelle in alto a destra. Bianche: rosso e blu alternati. Rosse: respiro rosso lento. Lampeggianti: colori normali. Viste fino a quattro stelle.
- **Esplosioni:** un impulso del colore dell'esplosione, al massimo uno al secondo. Riconoscimento ancora poco affidabile.

Dettagli, prove e idee future: [effetti per i giochi](game-effects.md).

**Attenzione:** sono luci lampeggianti, da non usare in presenza di persone fotosensibili.

## Un'altra app: Universal Ambient Light

La box accetta anche i colori di [Universal Ambient Light](https://github.com/vasmarfas/universal-ambient-light) di vasmarfas. Abbiamo provato la versione 2.7.0 sul TCL 55C7K, con YouTube e una Xbox. Prima fermare Colori LED TV, poi impostare:

| Voce | Valore |
|---|---|
| Uscita | UDP raw, indirizzo IP della box, porta 5568 |
| Ordine dei colori | BRG |
| LED | sinistra 7, alto 14, destra 7, in basso nessuno |
| Angolo di partenza e verso | come è montata la striscia; sulla nostra, in basso a destra e in senso antiorario, vista di fronte |
| Smoothing | spento |
| Cattura | MTK, tramite ADB |

Ha inviato circa 30 aggiornamenti al secondo. Non usa la mappa delle zone della box, e i giochi scuri sono risultati meno luminosi che con la nostra app.

## Licenza

`tvambi.c`, e quindi `tvambi-arm` e l'app per il TCL che lo contiene, contengono codice di Universal Ambient Light, usato con il permesso dell'autore e solo per scopi non commerciali. I testi in [licenses/](../../tv/licenses/UAL-permission-syncbox-no-hdmi.md) vanno tenuti insieme a ogni copia: vedi [crediti](credits.md#universal-ambient-light).

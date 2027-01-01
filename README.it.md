# Syncbox No HDMI: firmware modificato + modifica hardware RGBW

**Luci sincronizzate con la TV, senza cavi HDMI nella Sync Box Action.**

Firmware modificato e programmi per far seguire alla striscia della **LSC Smart Connect HDMI Sync Box Action 3225765** i colori letti **dentro la TV** e inviati via Wi-Fi. Alla box non è collegata nessuna sorgente HDMI: console e lettori restano attaccati alla TV.

[English](README.md) · **Italiano**

| Due progetti per la stessa box | Stato |
|---|---|
| **[Firmware modificato](#due-firmware-rgb-e-rgbw)**: la TV invia i colori via Wi-Fi, con pagina web, profili e Alexa | ✅ installato e provato con la striscia originale |
| **[Modifica hardware RGBW](docs/it/rgbw-mod.md)**: una sola spina e un solo cavo per la box e una striscia SK6812 RGBW, con foto e indicazioni | 🧪 montata e accesa, non ancora provata con una striscia RGBW |

Il firmware si può usare anche senza la modifica.

<!-- RIPRESA-VERA: quando c'è una ripresa reale, mettere qui docs/images/demo.gif e spostare sotto la simulazione -->
<img src="docs/images/simulation-it.webp" width="800" alt="Simulazione, disegnata e non ripresa: la striscia segue un tramonto e una città, poi mostra le luci della polizia e un respiro rosso, infine salta le bande nere di un film">

*Simulazione, non una ripresa reale. Le scene sono disegnate; i 28 colori vengono dallo stesso codice che gira sulla TV. [Come è fatta](docs/images/simulation/make.py).*

<img src="docs/images/diagram-it.svg" alt="Console e Fire Stick si collegano alla TV, la TV invia i colori alla box via Wi-Fi, la box pilota la striscia">

## Come funziona

- Le sorgenti non passano dalla box, quindi i suoi limiti video non contano: provato con una Xbox in 4K a 120 Hz collegata direttamente alla TV.
- Funzionano anche le app della TV che permettono la lettura dello schermo, per esempio YouTube.
- **I video protetti no**: se la TV o l'app vieta la lettura, i colori mancano. Il programma non aggira la protezione.
- **L'ingresso HDMI della box funziona ancora**, come alternativa per una singola sorgente: vedi [Fire Stick](docs/it/fire-stick.md#due-modi-di-collegarla).

## Si controlla dal telefono

<img src="docs/images/v0.7-profiles.png" width="700" alt="Home della box: accensione, profili, luminosità e colori">

<img src="docs/images/v0.6-map-update.png" width="460" alt="Mappa delle zone e aggiornamento dal browser">

Le schermate vengono dalle pagine della box, aperte con una box simulata.

## Che cosa serve

| Pezzo | Obbligatorio | Note |
|---|---|---|
| LSC Sync Box Action **3225765**, scheda `A4E32MGS02KR_V5`, con la sua striscia | sì | va aperta e riprogrammata: vedi [installazione](docs/it/install.md) |
| TV Android che legge e invia i colori | sì | **provato solo su TCL 55C7K**, Android 14 |
| Debug USB acceso sulla TV | sì | niente root; leggere prima [i rischi](docs/it/tv.md#porta-adb) |
| Amazon Fire Stick con l'app Colori LED | no | solo se si usa una Fire Stick: provata una 4K Max |
| Adattatore USB-seriale a **3,3 V** e saldatore | sì | per il backup e la prima scrittura |
| Striscia SK6812 RGBW e **alimentatore 12 V separato** | no | solo per il [firmware RGBW](#due-firmware-rgb-e-rgbw), sperimentale |

## Dentro la box

<img src="docs/images/board-it.webp" width="800" alt="Lato componenti della scheda con le etichette: HK32C030C8T7, ESP32-D0WD-V3 e la sua flash, connettore seriale 5J1, pulsante BOOT 5S1, modulo Wi-Fi T1-U-HL con il BK7238, ingresso 12 V, porte HDMI, GSV2002, uscita della striscia, connettore seriale 6J2">

*Scheda vera, unita da quattro foto al microscopio. Numero di serie e codice QR del modulo sono coperti. Primi piani dei chip e piedinature sono nella [pagina della scheda](docs/it/board.md).*

**L'uscita della striscia LED ha la forma di una porta USB ma porta 12 V: non collegarci mai PC, telefoni o chiavette.** I suoi quattro contatti, da sinistra a destra in questa foto: +12 V comandati, consenso ai 12 V, dati, GND.

## Quali TV

**Essere una Android TV non basta**: servono il servizio di cattura MediaTek, la libreria trovata sul TCL e un firmware che li conceda al Debug USB.

| TV | Stato |
|---|---|
| TCL 55C7K, Android 14 | ✅ provata da noi |
| Altri TCL con lo stesso servizio MediaTek | 👥 altri leggono lo schermo su 55C7L e C6K con programmi diversi; non provati con questo |
| Hisense, Sony, Xiaomi e altre Google TV con MediaTek | ❔ nessuna prova con questo programma, probabilmente va adattato |
| Samsung, LG, Roku, Vizio, Hisense VIDAA, TV senza MediaTek | ❌ non con questo programma |

Prima di comprare o aprire qualcosa, leggere [quali TV possono funzionare](docs/it/compatibility.md) e fare il controllo in sola lettura.

## Che cosa è provato

| Provato | Esito |
|---|---|
| Xbox in 4K a 120 Hz collegata alla TV | circa 60 invii al secondo, striscia fluida e in tempo a occhio |
| YouTube e Rakuten TV sul TCL | colori presenti |
| Fire Stick 4K Max con VLC | colori presenti, tramite l'app Colori LED |
| Prime Video da Fire Stick collegata alla TV | colori nei menu, **assenti nei film protetti** |
| Prime Video da Fire Stick [collegata alla box](docs/it/fire-stick.md#due-modi-di-collegarla), 4K60 | colori presenti, circa 60 al secondo, senza app |
| Accensione, spegnimento e riavvio della TV | la striscia segue da sola, senza PC |
| Firmware RGB v0.9 della box | installato e provato |
| Alexa con un Echo vero | trova il dispositivo "Striscia" e lo comanda |

| Non provato o incerto | Stato |
|---|---|
| Altri modelli di TV | nessuna prova nostra: vedi [compatibilità](docs/it/compatibility.md) |
| Novità della **v0.10.1**, quella di questi sorgenti: accensione da Alexa, home e pulsante anche a TV spenta | provata su una box vera |
| Novità della v0.10.0: scelta automatica tra i colori via Wi-Fi e l'HDMI della box | provata su una box vera con Prime Video e Xbox |
| Password scelta al primo avvio, riavvio dalla spina, profili, mappa, Alexa | provati su una box vera con la v0.10.0 |
| Recupero della password dal pulsante, numero di LED diverso, avviso se si sceglie il firmware per l'altra striscia | provati solo al PC |
| Esplosioni e lampi nei giochi | soglie tarate su una sola esplosione |
| Striscia RGBW | mai provata su una striscia vera |
| Netflix e DAZN sulla TV | da provare; se protetti non danno colori |

Elenco completo nel [registro delle prove](docs/it/test-log.md) e in [versioni](docs/it/versions.md).

## Confronto con altri sistemi

Il vantaggio è reale, ma **non è un primato**: altri sistemi fanno a meno dell'HDMI nella box, in modi diversi.

| Sistema | Sorgenti attraverso la box | App della TV | Che cosa richiede |
|---|---|---|---|
| Sync box HDMI, per esempio [Govee AI Sync Box 2](https://us.govee.com/blogs/tv-lighting/how-to-setup-govee-ai-sync-box-2-to-tv) | sì | no | cavi HDMI nella box |
| Telecamera, per esempio [Govee Backlight 3 Pro](https://9to5google.com/2026/11/13/govee-tv-backlight-3-pro-review/) | no | legge ciò che si vede | telecamera davanti allo schermo |
| [App Hue Sync per TV](https://www.philips-hue.com/en-gb/support/article/philips-hue-sync-guide/000020) | no | sì | certi TV Samsung e LG recenti, Hue Bridge e luci Hue |
| [PicCap](https://repo.webosbrew.org/apps/org.webosbrew.piccap/) su TV LG | no | sì, tranne i contenuti protetti | root della TV e un ricevitore Hyperion o HyperHDR |
| [Universal Ambient Light](https://github.com/vasmarfas/universal-ambient-light) | no | dipende dalla TV | un controller LED compatibile |
| [HyperionCapture](https://github.com/PatrikTheDev/HyperionCapture) | no | sì, app protette non provate | TCL 55C7L e un ricevitore Hyperion o HyperHDR |
| **Questo progetto** | **no** | **sì, tranne i contenuti protetti** | TCL 55C7K e questa box modificata |

La particolarità è l'insieme: una box HDMI economica usata senza HDMI, con un TV TCL che le invia i colori senza root, comprese le console collegate alla TV. Il firmware vevsvevs accettava già colori dalla rete. Nemmeno leggere gli ingressi HDMI senza root è un'esclusiva: lo fanno HyperionCapture su un TCL 55C7L e [un altro progetto](https://github.com/fvnttm/xiaomi-tv-govee-ambilight) su una TV Xiaomi. Universal Ambient Light usa la stessa libreria TCL di questo progetto.

## Luci che reagiscono al gioco

In **GTA VI** la striscia può seguire la polizia: rosso e blu mentre ti insegue, un respiro rosso lento mentre ti cerca, colori normali quando la semini. Il programma sulla TV legge le stelle sullo schermo, senza mod e senza aggiungere niente alla console. Ci sono anche le esplosioni, ancora sperimentali.

Sono regole scritte a mano e tarate su registrazioni del gioco, non un modello di intelligenza artificiale. La stessa idea potrebbe valere per altri giochi, o per le partite di calcio, con la striscia che festeggia il gol nei colori della squadra che ha segnato. Per ora sono idee, non funzioni. [Come funziona e che cosa è stato provato](docs/it/game-effects.md).

**Attenzione:** questi effetti fanno lampeggiare le luci. All'inizio sono spenti: non attivarli vicino a persone fotosensibili.

## Che cosa abbiamo aggiunto

**Nella box**, partendo dal firmware di vevsvevs:

- mappa delle zone da allineare agli angoli della TV con il telefono;
- aggiornamento dei due chip dal browser, protetto da password;
- profili: Gioco, Cinema, Calcio, Notte e personali;
- pagine in italiano e in inglese, con [altre lingue](docs/it/rgbw.md#lingua-delle-pagine) facili da aggiungere;
- spegnimento della striscia quando non arrivano colori;
- comandi Alexa in rete locale, senza account aggiuntivi: provati con un Echo vero.

**Sulla TV e sulla Fire Stick:**

- programma `tvambi`, che legge i bordi e invia i colori;
- app che lo riavvia all'accensione della TV;
- app per la Fire Stick;
- eliminazione delle bande nere dei film;
- pulsanti per schiarire o scurire le [scene scure](docs/it/tv.md#regolazioni) dalle due app;
- effetti per GTA VI, spenti in partenza: luci della polizia ed esplosioni: vedi [effetti](docs/it/game-effects.md).

## Installazione

1. [Fare il backup dei due chip](docs/it/backup.md). **Senza backup non si torna al firmware originale.**
2. Scaricare i file pronti dalle [release](https://github.com/Gr3c0IT/syncbox-no-hdmi/releases), oppure compilarli, e [installare il firmware della box](docs/it/install.md).
3. [Preparare la TV](docs/it/tv.md).
4. Allineare la striscia da `http://IP-DELLA-BOX/mappa`.
5. Se serve, [installare l'app sulla Fire Stick](docs/it/fire-stick.md).

I file pronti non contengono password: ognuno sceglie la propria al primo avvio.

## Due firmware: RGB e RGBW

Il modulo Wi-Fi ha due firmware distinti. Si sceglie in base alla striscia e non sono intercambiabili: con quello sbagliato i colori sono errati.

| | RGB | RGBW, **sperimentale** |
|---|---|---|
| File | `firmware/bk7238/hdmi_syncbox.yaml` | `firmware/bk7238/hdmi_syncbox_rgbw.yaml` |
| Striscia | quella originale, 28 zone | SK6812 RGBW a 12 V, 60 LED/m, controllabile LED per LED |
| Zone | 7 a sinistra, 14 sopra, 7 a destra | 155 LED: 41 a sinistra, 73 sopra, 41 a destra |
| Alimentazione | alimentatore della box | **alimentatore separato** a 12 V per la striscia, circa 5 A (stima per 2,6 m) |
| Stato | v0.10.1 installata e provata su una box vera | compila, **mai provato su una striscia vera** |

Con la RGBW il bianco viene calcolato dalla box e il numero di LED va adattato nel file. Alla box si collegano solo dati e massa: i 12 V arrivano dall'alimentatore separato. Prima di collegare qualcosa leggere la [guida RGBW](docs/it/rgbw.md).

### Novità: una sola spina per box e striscia RGBW

[<img src="docs/images/rgbw-mod/inside-it.webp" width="640" alt="Retro della scheda modificata con le etichette: massa alla piazzola C, +12 V alla piazzola A tramite fusibile, dati al pin 2 tramite resistenza da 453 ohm">](docs/it/rgbw-mod.md)

Una piccola modifica hardware porta fuori dalla box, con un solo cavo, 12 V protetti da fusibile, massa e dati: la striscia RGBW non ha più bisogno di un suo alimentatore. La [guida passo passo](docs/it/rgbw-mod.md) ha foto con le indicazioni, schema e tutte le misure. Stato: montata e accesa, **non ancora provata con una striscia RGBW**.

## Cartelle

| Cartella | Contenuto |
|---|---|
| `firmware/bk7238/` | sorgenti ESPHome per il modulo Wi-Fi |
| `firmware/esp32/` | firmware matiserv v14.7, non modificato, e script di aggiornamento |
| `tools/` | scrittura, ripristino e prove |
| `tv/` | programma e app per TV e Fire Stick |
| `docs/` | backup, installazione, scheda, prove, versioni |

## Crediti e licenze

Realizzato da **[Gr3c0IT](https://github.com/Gr3c0IT)** insieme a **Claude** di Anthropic.

Il progetto esiste grazie a **[matiserv](https://github.com/matiserv/action-hdmi-sync-box)**, **[vevsvevs](https://github.com/vevsvevs/action-hdmi-syncbox)** e **[Universal Ambient Light](https://github.com/vasmarfas/universal-ambient-light)** di vasmarfas, con il server MTK AIDL originale di LorexIQ. Grazie anche a **[Clean Your TV](https://github.com/Gathin23/cleanyourtv)** di Gathin23, usato per ripulire la TV delle prove. Dettagli in [CREDITI.md](docs/it/credits.md).

Licenza [MIT](LICENSE), **tranne** `tv/tvambi.c` e i programmi che lo contengono, compresa l'app per il TCL: usano codice di Universal Ambient Light con il [permesso dell'autore](tv/licenses/UAL-permission-syncbox-no-hdmi.md), solo per uso non commerciale. [Condizioni complete](docs/it/credits.md#universal-ambient-light).

Si procede a proprio rischio: aprire la box fa probabilmente perdere la garanzia e un errore può renderla inutilizzabile. Progetto indipendente, non legato ad Action, LSC, TCL, Amazon, Microsoft o ad altri marchi citati.

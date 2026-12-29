# Prove

Stato al 29/12/2026. Tutte su una sola box, un TCL 55C7K, una Xbox Series X e una Fire Stick 4K Max.

## Riuscite su apparecchi veri

| Prova | Esito |
|---|---|
| Backup dei due chip, due letture ciascuno | identiche |
| Prima scrittura del BK7238 via cavo | verifica corretta |
| Prima scrittura dell'ESP32 v14.7 via cavo | impronta verificata |
| Aggiornamento Wi-Fi del BK7238 | circa 10 s, anche da iPhone |
| Aggiornamento Wi-Fi dell'ESP32 da terminale | circa 15 s |
| Firmware RGB v0.9 sulla box | installato e provato |
| Alexa con un Echo vero | trova "Striscia" e la comanda |
| Invio al BK7238 interrotto a metà | resta la versione precedente |
| Xbox 4K a 120 Hz collegata alla TV | circa 60 invii/s, fluida e in tempo a occhio |
| Striscia accesa e spenta con la TV | confermato |
| Riavvio completo del TCL | la striscia riparte senza PC |
| Fire Stick con VLC | colori presenti, app avviata da sola |
| Bande nere con Rakuten TV sul TCL | stabili |
| Luci della polizia in GTA VI | sirena e respiro rosso visti in partita |

## Limiti noti

- **Video protetti:** nessun colore. Con Prime Video funzionano i menu, non i film protetti.
- **Fire Stick:** il TCL non può leggere il suo ingresso HDMI (HDCP 2.2), quindi serve l'app. Le app che vietano la cattura restano senza colori.
- **Debug USB:** deve restare acceso sulla TV.
- **Frequenza variabile (VRR):** provata con un gioco rimasto quasi fermo a 120 Hz.
- **Alexa, luminosità dal 2 % al 9 %:** nella 0.9 e nella 0.9.1 richiama un profilo invece di abbassare la luce. Sarà tolto nella prossima versione.
- **Ritardo tra immagine e luci:** giudicato a occhio, mai misurato.

## Da provare

- altre TV e altri processori;
- novità della v0.9.1 sulla box: avviso sul tipo di firmware e numero di LED configurabile;
- profili sulla box;
- aggiornamento dell'ESP32 dalla pagina `/aggiorna`;
- ripristino completo del firmware originale;
- esplosioni e lampi: finora tarati su una sola esplosione;
- app Fire Stick 1.4 con un film a bande nere;
- effetti dell'app TCL 1.8 con la console: il filtro sull'ingresso HDMI è verificato solo al PC;
- decoder, YouTube HDR, Netflix e DAZN sulla TV;
- striscia RGBW.

Le prove automatiche al PC sono `tv/prova.py` e `tv/prova_effetti.py`: richiedono Linux, Python 3, `gcc` e Java.

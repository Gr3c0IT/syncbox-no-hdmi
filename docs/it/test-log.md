# Prove

[English](../en/test-log.md)

Stato al 01/01/2027. Tutte su una sola box, un TCL 55C7K, una Xbox Series X e una Fire Stick 4K Max.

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
| Firmware v0.10.0: film di Prime con l'app Colori LED aperta, passaggio alla Xbox e ritorno | la box cambia sorgente da sola |
| Firmware v0.10.1: accensione da Alexa a TV spenta e ritorno ad Ambilight | funziona |
| Firmware v0.10.0: password, riavvio dalla spina, Alexa, profili, mappa, spegnimento con la TV | funzionano |
| Fire Stick nell'ingresso HDMI della box, firmware v0.9.3, film di Prime Video in 4K60, senza app | colori presenti, circa 60 al secondo |
| Bande nere con Rakuten TV sul TCL | stabili |
| [Universal Ambient Light](https://github.com/vasmarfas/universal-ambient-light) 2.7.0 sul TCL verso la box, YouTube e Xbox | 28-31 aggiornamenti al secondo; 20 s su immagine ferma senza perdere la sorgente |
| App TCL aggiornata dalla 1.9 alla 1.9.1 | impostazioni e autorizzazione conservate; programma fermato e rilanciato dall'app in 12 s, 60 aggiornamenti al secondo |
| App TCL 1.10, pulsanti delle scene scure | valore cambiato sulla box e applicato in circa 3 s; il colore medio cambia |
| App TCL 1.10, programma fermato apposta | rilanciato dall'app in 13 s, 60 aggiornamenti al secondo |
| App Fire Stick 1.6, pulsanti delle scene scure con un video scuro in VLC | più chiaro a +2, più scuro a -2, stesso colore di prima a 0 |
| Luci della polizia in GTA VI | sirena e respiro rosso visti in partita |

## Limiti noti

- **Video protetti letti dalla TV o dall'app:** nessun colore. Con Prime Video funzionano i menu, non i film protetti.
- **Fire Stick:** il TCL non può leggere il suo ingresso HDMI (HDCP 2.2), quindi serve l'app, oppure si collega la Fire Stick all'[ingresso HDMI della box](fire-stick.md#due-modi-di-collegarla). Con l'app, i programmi che vietano la cattura restano senza colori.
- **Debug USB:** deve restare acceso sulla TV.
- **Frequenza variabile (VRR):** provata con un gioco rimasto quasi fermo a 120 Hz.
- **Ritardo tra immagine e luci:** giudicato a occhio, mai misurato.

## Da provare

- altre TV e altri processori;
- tempi della v0.10.1 sulla box, misurati solo al PC;
- prima scrittura via cavo del file già pronto 0.10.1 (lo stesso formato è stato usato con la v0.1);
- recupero della password dal pulsante, pagine in inglese sulla box, luminosità Alexa dall'1 %, avviso sul tipo di firmware e numero di LED diverso da 28;
- aggiornamento dell'ESP32 dalla pagina `/aggiorna`;
- ripristino completo del firmware originale;
- esplosioni e lampi: finora tarati su una sola esplosione;
- app Fire Stick 1.5 con un film a bande nere;
- effetti dell'app TCL 1.9 con la console: il filtro sull'ingresso HDMI è verificato solo al PC;
- altre sorgenti e altre app attraverso l'ingresso HDMI della box, compresi Netflix e DAZN;
- decoder, YouTube HDR, Netflix e DAZN sulla TV;
- Universal Ambient Light con Smoothing acceso: al PC, a immagine ferma, la striscia poteva spegnersi;
- pulsanti delle scene scure nelle app: giudizio a occhio con un film, prova con la Xbox e valori limite;
- riavvio completo di TV e Fire Stick con le app 1.10 e 1.6;
- striscia RGBW;
- [modifica RGBW](rgbw-mod.md): montata e alimentata senza strisce (12,11 V sulla linea dei +12 V); mancano la tensione sul filo dati, la striscia originale dopo la modifica, il condensatore e la prova sotto carico.

Le prove automatiche al PC sono `tv/test_tvambi.py` e `tv/test_effects.py`: richiedono Linux, Python 3, `gcc` e Java.

# Versioni

[English](../en/versions.md)

## Firmware BK7238

| Versione | Novità | Stato |
|---|---|---|
| 0.10.1 | a TV spenta Alexa, home e pulsante accendono una luce fissa; Ambilight torna con l'immagine | RGB installata e provata su una box vera |
| 0.10.0 | scelta automatica tra i colori via Wi-Fi e l'HDMI della box; prima con i file già pronti | RGB installata e provata su una box vera |
| 0.9.3 | nessuna password nel firmware: si sceglie al primo avvio; password dimenticata recuperabile dal pulsante; nome per Alexa modificabile dalla home | compresa nella 0.10.0 |
| 0.9.2 | pagine in italiano e inglese; Alexa imposta solo la luminosità, dall'1 % al 100 %; nome per Alexa configurabile | compresa nella 0.10.0 |
| 0.9.1 | nomi RGB e RGBW distinti, con avviso se si carica quello sbagliato; numero di LED configurabile | compresa nella 0.10.0; avviso e numero di LED provati solo al PC |
| 0.9 | Alexa con il solo dispositivo "Striscia" | installata e provata |
| 0.8 | Alexa in rete locale; gamma ed effetti per la TV | provata sulla box |
| 0.7 | profili | compresa nella 0.8 |
| 0.6 | pagina principale in italiano, stile unico | compresa nella 0.8 |
| 0.5 | striscia spenta quando non arrivano colori | provata sulla box |
| 0.4 | aggiornamento dal browser | provata sulla box |
| 0.3 | mappa delle zone | provata sulla box |
| 0.1 | base vevsvevs con aggiornamento dell'ESP32 via Wi-Fi | provata sulla box |

La 0.2 era una prova per la striscia RGBW, mai caricata su una box e ora sostituita da `hdmi_syncbox_rgbw.yaml`.

## App per TV e Fire Stick

| App | Novità | Stato |
|---|---|---|
| TV 1.10 | pulsanti per schiarire o scurire le scene scure, per tutte le sorgenti | provata dal vivo sul TCL 55C7K |
| Fire Stick 1.6 | gli stessi pulsanti, solo per i colori della Fire Stick | provata dal vivo su una Fire Stick 4K Max con VLC |
| TV 1.9.1 | testi delle licenze dentro l'app | provata dal vivo |

## Profili iniziali

| Profilo | Luminosità | Morbidezza | Intensità colori |
|---|---|---|---|
| Gioco | 100 % | 20 ms | 1,6 |
| Cinema | 60 % | 150 ms | 1,2 |
| Calcio | 90 % | 80 ms | 1,8 |
| Notte | 25 % | 300 ms | 1,1 |

Si aggiunge **Personale**, creato con le regolazioni in uso. I profili sono al massimo 8.

## Alexa

La box si presenta a un Echo come un ponte Philips Hue. "Accendi la striscia" porta ad Ambilight. Un Echo vero trova "Striscia" e la comanda.

Le percentuali impostano solo la luminosità. I profili si scelgono dalla pagina della box.

## Per altri programmi in rete

| Richiesta | Uso |
|---|---|
| UDP 5568 | colori: 3 byte per zona, ordine BRG, 84 byte con 28 zone |
| `GET /map.json` | mappa delle zone |
| `GET /profiles.json` | elenco dei profili |
| `POST /profiles/apply` con `n=Cinema` | richiama un profilo; con `if_on=1` solo se la striscia è accesa |
| `GET /tv.json` | gamma ed effetti per la TV |

# Versioni del firmware BK7238

| Versione | Novità | Stato |
|---|---|---|
| 0.9.1 | nomi RGB e RGBW distinti, con avviso se si carica quello sbagliato; numero di LED configurabile | novità provate solo al PC |
| 0.9 | Alexa con il solo dispositivo "Striscia"; profili dalle routine | installata e provata; routine non provate |
| 0.8 | Alexa in rete locale; gamma ed effetti per la TV | provata sulla box |
| 0.7 | profili | compresa nella 0.8 |
| 0.6 | pagina principale in italiano, stile unico | compresa nella 0.8 |
| 0.5 | striscia spenta quando non arrivano colori | provata sulla box |
| 0.4 | aggiornamento dal browser | provata sulla box |
| 0.3 | mappa delle zone | provata sulla box |
| 0.1 | base vevsvevs con aggiornamento dell'ESP32 via Wi-Fi | provata sulla box |

La 0.2 era una prova per la striscia RGBW, mai caricata su una box e ora sostituita da `hdmi_syncbox_rgbw.yaml`.

## Profili iniziali

| Profilo | Luminosità | Morbidezza | Intensità colori |
|---|---|---|---|
| Gioco | 100 % | 20 ms | 1,6 |
| Cinema | 60 % | 150 ms | 1,2 |
| Calcio | 90 % | 80 ms | 1,8 |
| Notte | 25 % | 300 ms | 1,1 |

Si aggiunge **Personale**, creato con le regolazioni in uso. I profili sono al massimo 8.

## Alexa

La box si presenta a un Echo come un ponte Philips Hue. "Accendi la striscia" porta ad Ambilight. La luminosità dal 2 % al 9 % richiama un profilo, così si può legare a una frase con le routine dell'app Alexa. Un Echo vero trova "Striscia" e la comanda. **Le routine per i profili non sono ancora provate.**

## Per altri programmi in rete

| Richiesta | Uso |
|---|---|
| UDP 5568 | colori: 3 byte per zona, ordine BRG, 84 byte con 28 zone |
| `GET /map.json` | mappa delle zone |
| `GET /profiles.json` | elenco dei profili |
| `POST /profiles/apply` con `n=Cinema` | richiama un profilo; con `if_on=1` solo se la striscia è accesa |
| `GET /tv.json` | gamma ed effetti per la TV |

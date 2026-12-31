# Firmware RGB e RGBW, versione 0.10.1

[English](../en/rgbw.md)

Due firmware separati per il modulo BK7238 della box, compilati dagli stessi sorgenti:

| File | Striscia | Stato |
|---|---|---|
| `hdmi_syncbox.yaml` (RGB) | quella originale, 28 zone, alimentata dalla box | la v0.10.1 è installata e provata su una box vera, Alexa compresa |
| `hdmi_syncbox_rgbw.yaml` (RGBW) | SK6812 RGBW indirizzabile, un chip per LED | **sperimentale: mai provato su una box né su una striscia RGBW** |

Le funzioni sono le stesse: home, mappa, profili, effetti, Alexa e aggiornamento dal browser. La versione RGBW aggiunge il gruppo "Striscia RGBW" (uso e luminosità del LED bianco, ordine dei colori) e la memoria libera.

La pagina mostra "0.10.1 RGB" oppure "0.10.1 RGBW". Se il file scelto in Aggiornamento è per l'altro tipo di striscia, non viene selezionato, compare un avviso e il pulsante diventa "Passa al firmware RGBW" (o RGB). Il tipo si legge anche da un `.uf2` caricato da solo. Le versioni fino alla 0.9.0 non hanno questo controllo.

## Avvisi hardware per la striscia RGBW

Questi avvisi valgono per una striscia con **alimentatore separato**, senza modificare la box. Per usare una spina sola c'è la [modifica RGBW illustrata](rgbw-mod.md), che preleva i 12 V dalla presa POWER tramite un fusibile.

1. **Alimentatore.** Quello trovato con la nostra box è da 12 V 1,5 A (18 W) e non basta per una striscia lunga. Calcola metri x W/m dichiarati dal venditore, più almeno il 25 %. Esempio: 2,6 m a 12 W/m sono 31 W, quindi 12 V 5 A.
2. **Tensione.** Deve essere quella della striscia. Una striscia da 5 V collegata a 12 V si distrugge.
3. **Alimentazione diretta.** Positivo e negativo della striscia vanno all'alimentatore, mai all'uscita della box. Metti un fusibile adatto sul positivo. Se in fondo il bianco diventa giallastro, alimenta anche l'altro capo.
4. **Collegamento alla box.** Solo due fili: pin 1 (GND) e pin 2 (dati) dell'uscita LED. I pin 3 (consenso dei 12 V) e 4 (12 V) restano liberi. La massa di striscia, alimentatore e box deve essere in comune.
5. **Il connettore ha la forma di una USB ma non lo è: porta 12 V.** Non collegarci mai un computer, un telefono o un caricatore.
6. **Livello dei dati.** Sulla nostra box (scheda A4E32MGS02KR_V5) abbiamo misurato circa 5 V, sufficienti. Su altre revisioni misuralo: sotto 3,4 V serve un adattatore 74AHCT125 alimentato a 5 V; sopra 5,5 V non collegare la striscia.
7. **Un chip per LED.** Le strisce 12 V con un chip ogni 3 LED contano come un LED ogni gruppo. Le strisce RGBW a 5 fili, senza chip, non funzionano.
8. **Prima accensione** a luminosità bassa, controllando che striscia, fili e alimentatore non scaldino.
9. **Non scambiare i firmware.** Con la striscia originale il firmware RGBW dà colori sbagliati, e viceversa.

## Adattarla a un'altra TV

Il numero di LED si sceglie prima di compilare, nelle prime righe del file YAML. Il file RGBW già pronto vale solo per 41 LED a sinistra, 73 in alto e 41 a destra, 155 in tutto. Con un altro numero bisogna compilare.

| Voce | Significato | Predefinito RGBW |
|---|---|---|
| `strip_leds_left`, `_top`, `_right`, `_bottom` | LED per lato, massimo 128 per lato e 256 in tutto; 0 in basso se manca | 41, 73, 41, 0 |
| `strip_start_corner` | angolo di partenza, guardando la TV di fronte | `bottom_left` |
| `strip_direction` | `clockwise` o `counter_clockwise` | `clockwise` |
| `strip_color_order` | si può cambiare anche dalla pagina | `GRB` |

Senza il lato in basso si parte da `bottom_left` in senso orario o da `bottom_right` in senso antiorario. Gli angoli si rifiniscono poi dalla pagina Mappa, senza ricompilare. Se cambia il numero totale di zone, la mappa salvata prima non vale più e va rifatta.

Per una striscia RGB con un numero di zone diverso da 28 vale lo stesso, ma va anche cancellato il blocco `zone_map` da `hdmi_syncbox.yaml`. La configurazione è segnalata come errata se lo si dimentica.

Velocità massima della striscia RGBW: circa 94 aggiornamenti al secondo con 155 LED, 57 con 256. Oltre 245 LED si scende quindi sotto i 60 della TV. Con più di 122 LED RGBW i fotogrammi intermedi non sono disponibili.

## Lingua delle pagine

Italiano e inglese, secondo la lingua del browser; in tutti gli altri casi inglese. Si cambia dal menu in alto a destra nella home e la scelta resta in quel browser.
Per aggiungerne una: copiare `web/languages/en.json` in `web/languages/<codice>.json` (per esempio `fr.json`), tradurre i valori e `_nome`, poi lanciare `python3 web/generate.py`, che segnala i testi mancanti, e ricompilare.
I nomi dei profili sono dati: si cambiano dalla pagina, oppure in `profiles` nel file YAML prima di compilare.

## Alexa

**A TV spenta** la striscia è al buio e, dopo circa 15 secondi senza colori, risulta spenta. "Accendi" dà una luce fissa con l'ultimo colore scelto, bianco caldo la prima volta. Quando la TV manda un'immagine, Ambilight torna da solo. "Spegni" la tiene spenta fino al prossimo "accendi". Vale anche per la home e il pulsante della box. Se una Fire Stick resta accesa nell'HDMI della box, la striscia segue quella. Dalla v0.10.1.

La box si presenta come un ponte Philips Hue con un solo dispositivo, senza account né skill: acceso, luminosità dall'1 % al 100 % e colore. "Accendi" porta sempre ad Ambilight.
Il nome predefinito è "Striscia". Si cambia dalla home, sezione Sistema; poi bisogna chiedere ad Alexa di cercare di nuovo i dispositivi.

## Programma della TV

Non richiede modifiche: legge la mappa dalla box e manda tante zone quante ne ha la box. Il programma accetta fino a 400 zone, la box 256.

## Cosa è stato provato, solo al PC

- Compilazione: RGB 28 zone (flash 76,2 %, RAM 24,1 %), RGBW 155 zone (76,6 %, 24,2 %). La configurazione RGBW a 256 zone su quattro lati è stata compilata con la 0.9.1.
- Segnale RGBW calcolato dal codice reale: nessun errore di bit, impulsi da 0,31/0,92 e 0,62/0,62 µs, nei limiti del datasheet.
- Configurazioni: 3 e 4 lati, senso orario e antiorario, e rifiuto di quelle oltre i limiti.
- Alexa: ogni percentuale da 1 a 100 cambia solo la luminosità e nessun profilo.
- Pagine: tutte in italiano e in inglese, home RGB e RGBW, mappa con 155 e 256 zone, avviso sul tipo di firmware, 12 scenari di aggiornamento simulati.
- Programma TV: 465 e 768 byte per pacchetto, 60 al secondo, lati nell'ordine giusto.

Da provare su hardware: colori e bianco reali, tenuta del segnale su strisce lunghe, consumo, memoria libera durante l'uso.

# Modifica RGBW: una sola spina per box e striscia

[English](en/rgbw-mod.md)

Questa modifica porta fuori dalla box, con un solo cavo, tutto ciò che serve a una striscia SK6812 RGBW: +12 V protetti da fusibile, massa e dati. Il secondo alimentatore non serve più. L'uscita originale resta al suo posto e sulla scheda non si sostituisce nessun componente.

<img src="immagini/modifica-rgbw/steps-it.webp" width="560" alt="Animazione sulla foto vera della scheda: si accendono uno alla volta il filo di massa verso la piazzola C, il +12 V che passa dal fusibile e arriva alla piazzola A, e il filo dati che passa dalla resistenza. Poi la scheda si gira e il filo dati arriva al pin 2 dell'uscita LED, sul fronte">

*Animazione disegnata sulle foto vere della nostra scheda. Sul fronte il pin è quello giusto, ma il percorso del filo è indicativo. Il riquadro grigio copre il numero di serie; il bordo verde scuro è una zona che le foto non mostrano.*

## A che punto siamo

Aggiornato al 31 dicembre 2026, su una sola box con scheda `A4E32MGS02KR_V5`.

| Prova | Stato |
|---|---|
| Piazzole e pin identificati con il tester | ✅ fatto |
| Cavo, fusibile, resistenza e saldature sulla scheda | ✅ fatto |
| Prima accensione con l'alimentatore originale, senza strisce | ✅ 12,11 V sulla linea dei +12 V |
| Condensatore elettrolitico all'inizio della striscia | ⏳ da montare insieme alla striscia |
| Tensione sul filo dati del connettore nuovo | ⏳ da misurare |
| Striscia originale dopo la modifica | ⏳ da provare |
| Striscia RGBW vera, alimentatore da 5 A e 2,6 A continui | ⏳ da provare |
| Firmware RGBW su una box vera | ⏳ da provare |

**La parte elettrica è montata, ma non ha ancora acceso una striscia RGBW.** Chi la rifà adesso sta sperimentando insieme a noi.

## Sicurezza

- Lavora sempre con spina, HDMI e strisce **scollegati**. Dopo aver staccato la spina aspetta che la tensione scenda sotto 0,1 V: i condensatori restano carichi per un po' e falsano anche le misure in ohm.
- **Sul contatto rosso del connettore nuovo ci sono 12 V ogni volta che la box è alimentata**, anche a luci spente. Coprilo quando non lo usi.
- **Non collegare il connettore nuovo a una ventola, a una scheda madre o a un altro alimentatore.** Ha la forma di quello delle ventole, ma la piedinatura è diversa.
- Non usare mai connettori da rete elettrica, come quelli a tre poli dei PC: qualcuno potrebbe infilarci la 230 V.
- Collega una striscia alla volta: o l'originale o la RGBW, mai insieme.
- La modifica probabilmente fa decadere la garanzia, e un errore può rovinare la box. Fai prima il [backup dei due chip](backup.md).

## Schema

<img src="immagini/modifica-rgbw/schema-it.svg" width="100%" alt="Schema elettrico: +12 V dalla piazzola A al fusibile da 5 A e ai fili rossi; massa dalla piazzola C ai fili neri e gialli; dati dal pin 2 alla resistenza da 453 ohm e ai fili blu. Condensatore da 1000 microfarad tra +12 V e massa all'inizio della striscia">

| Filo del cavo | Funzione | Percorso |
|---|---|---|
| rosso | +12 V | piazzola **A** (retro), fusibile, connettore |
| nero + giallo | massa | piazzola **C** (retro), connettore |
| blu | dati | **pin 2** dell'uscita LED (fronte), 453 ohm, connettore |

La corrente della striscia non attraversa le piste sottili della scheda: +12 V e massa si prendono sui piedini della presa POWER. La portata della presa stessa non è ancora stata provata sotto carico.

## Occorrente

| Pezzo | Quello che abbiamo usato | Note |
|---|---|---|
| Cavi | 2 prolunghe per ventola PWM a 4 poli, uguali | servono due in parallelo, vedi sotto |
| Fusibile | lamellare auto **mini** da 5 A, spesso 4 mm | un 4 A è ancora meglio; oltre 5 A no |
| Resistenza | 453 ohm, SMD di recupero | vanno bene valori tra 220 e 470 ohm |
| Filo da 0,5 mm² | bianco | +12 V e massa |
| Filo da 0,3 mm² | bianco | dati |
| Filo smaltato | 0,1-0,2 mm | dal pin 2 al retro, solo dati |
| Isolamento | Kapton, termorestringente, fascetta | |
| Condensatore elettrolitico | 1000 µF, almeno 16 V | all'inizio della striscia, non dentro la box |
| Alimentatore | 12 V, 5 A, positivo al centro | con protezione da corto e sovraccarico; **da comprare solo per la striscia RGBW** |
| Striscia | SK6812 RGBW 12 V, 60 LED/m, un chip per LED | vedi la [guida RGBW](rgbw.md) |

**Perché due cavi.** A 12 W/m, 2,6 m di striscia assorbono al massimo circa 31 W, cioè 2,6 A. I contatti di questi connettori sono dati per circa 3 A: con uno solo saremmo al limite, con due la corrente si divide. Sul nostro filo rosso abbiamo misurato 44,5 mV di caduta a 1 A su 24 cm, connettore compreso.

**Perché un fusibile da 5 A.** Protegge i fili da un corto, non limita il consumo. È pari alla corrente dell'alimentatore, quindi anche l'alimentatore deve avere la sua protezione.

## 1. Riconoscere i punti di saldatura

### Retro: +12 V e massa

Guarda il retro della scheda con le prese HDMI in alto. Vicino alla presa POWER ci sono tre piazzole in fila.

<img src="immagini/modifica-rgbw/pads-it.webp" width="800" alt="Retro della scheda vicino alla presa POWER: da sinistra piazzola C, massa; piazzola B, massa, da lasciare libera; piazzola A, +12 V. Accanto ad A il condensatore 3C3">

| Misura, a box scollegata | Sulla nostra scheda |
|---|---|
| perno centrale della presa e A | 0,3 ohm |
| schermo HDMI e B, schermo HDMI e C | 0,4 ohm |
| B e C | 0,2 ohm |
| A e C | 0,73 Mohm |

Con l'alimentatore originale collegato, tra A (positivo) e C abbiamo letto 12,08 V. **Se i tuoi valori non corrispondono, fermati:** potresti avere un'altra revisione.

### Fronte: dati

Gira la scheda e metti l'HDMI a sinistra e il foro H4 a destra. I quattro contatti dell'uscita LED si contano **da destra**.

<img src="immagini/modifica-rgbw/pin2-it.webp" width="800" alt="Fronte della scheda sopra l'uscita LED: da destra pin 1 massa, pin 2 dati, pin 3 consenso ai 12 volt, pin 4 più 12 volt comandati, foro H4 a destra">

Il pin 2 deve dare circa 0,3 ohm con il secondo contatto da destra dentro la presa, e non deve essere in corto con i pin 1 e 3. **Il pin 4 può portare 12 V:** un ponte verso i dati rovinerebbe la scheda o la striscia.

## 2. Preparare il cavo

<img src="immagini/modifica-rgbw/cable-it.webp" width="900" alt="Quattro foto: la prolunga per ventola PWM; le due femmine affiancate; i fili uniti colore con colore; il cavo finito, lungo 24 cm, con tre fili bianchi da 7,5 cm">

1. Taglia a metà due prolunghe uguali. Le metà con i **fori** vanno sulla box, quelle con gli **aghi** sulla striscia: così i contatti sotto tensione restano coperti.
2. Unisci le due metà con i fori, colore con colore.
3. Salda le prolunghe bianche: 0,5 mm² sul **rosso**, 0,5 mm² su **nero e giallo insieme**, 0,3 mm² sul **blu**. Infila la termorestringente prima di saldare.
4. Segna subito i tre fili bianchi, perché sono uguali. Noi abbiamo usato un segno rosso per i +12 V, un segno blu a penna per la **massa** e nessun segno per i dati. Un'etichetta scritta è più chiara.
5. Controlla col cicalino: ogni filo bianco suona con i suoi fori su **entrambi** i connettori e resta muto con gli altri.

I colori delle ventole possono cambiare da un produttore all'altro. Fidati del cicalino, non del colore.

## 3. Montare il fusibile

<img src="immagini/modifica-rgbw/fuse-it.webp" width="800" alt="Fusibile lamellare mini da 5 A con il filo +12 V segnato di rosso saldato a un dente; l'altro dente è ancora libero e va alla piazzola A">

1. Salda il filo dei +12 V che arriva dal connettore su un dente. Il fusibile non ha verso.
2. Salda sull'altro dente un filo nuovo da 0,5 mm², lungo circa 10 cm.
3. Scalda ogni dente per 2-3 secondi al massimo, tenendolo con una pinzetta vicino alla plastica: il calore può rovinare il fusibile.
4. Copri ogni dente con la sua termorestringente, fino alla plastica.
5. Controlla che i due fili suonino ancora tra loro.

## 4. Saldare sulla scheda

<img src="immagini/modifica-rgbw/inside-it.webp" width="900" alt="Retro della scheda dopo la modifica, con le etichette: filo di massa verso la piazzola C, filo +12 V verso il fusibile e poi piazzola A, filo dati verso la resistenza da 453 ohm, filo smaltato che gira sul bordo fino al pin 2">

*Foto scattata prima di isolare i tratti nudi. Prima di chiudere vanno coperti con il Kapton.*

1. **Massa su C.** Assorbe calore: punta larga, circa 370 °C e flussante.
2. **+12 V su A**, dal filo che esce dal fusibile. Nessun ponte verso B, che è massa, e nessun contatto con 3C3.
3. **Dati**, come nel paragrafo seguente.
4. Fissa il fusibile con il Kapton, lontano dal cuscinetto termico.

### La linea dei dati

<img src="immagini/modifica-rgbw/data-it.webp" width="800" alt="Primo piano della linea dati: dal bordo della scheda il filo smaltato scende fino alla resistenza da 453 ohm, da cui parte il filo bianco dei dati. A destra il cuscinetto termico">

1. Togli lo smalto da circa 1 mm di filo, stagna la punta e saldala sul pin 2, dietro la presa.
2. Gira il filo attorno al bordo della scheda e fissalo aderente. Non deve passare sotto una vite o dove il guscio stringe.
3. Sul retro appoggia la resistenza su un pezzetto di Kapton. Va **in serie**: un capo al filo smaltato, l'altro al filo bianco dei dati. Mai verso massa.
4. Copri la resistenza e blocca il filo bianco, così uno strattone non arriva al pin 2.

## 5. Uscita del cavo e chiusura

<img src="immagini/modifica-rgbw/exit-it.webp" width="800" alt="Fessura sul lato corto del guscio, accanto alla presa POWER: entrano solo i tre fili bianchi, il cavo nero resta fuori">

1. Fai una fessura sul lato corto del guscio, accanto alla presa POWER.
2. Fai entrare solo i tre fili bianchi e stringi una fascetta **all'interno**, contro gli strappi.
3. **Copri con il Kapton i tratti nudi su A, su C e sulla resistenza.** Sul coperchio c'è una piastra di alluminio che può metterli in contatto.
4. Rimetti il cuscinetto termico al suo posto. Tra scheda e coperchio abbiamo misurato 5 mm: il coperchio deve chiudersi senza spingere sul fusibile.

## 6. Controlli prima di dare corrente

Tutto scollegato, condensatori scarichi:

| Tra | Atteso |
|---|---|
| A e C | centinaia di kohm. Noi: tra 280 e 320 kohm dopo la modifica |
| contatto rosso e contatto nero del connettore | come sopra, mai pochi ohm |
| contatto rosso e A | suona |
| contatti nero e giallo, e C | suona |
| contatto blu e pin 2 | circa 453 ohm: **non suona**, ed è normale |
| contatto blu e pin 1, 3 e 4 | non suona |
| contatto blu e contatto rosso | non suona |

Leggi sempre l'unità sul display: 224 kohm vanno bene, 224 ohm sono un guasto.

**Prima accensione**, con l'alimentatore originale e **nessuna striscia**. Con odore, fumo o qualcosa che scotta stacca subito.

| Misura in V DC, puntale nero sul contatto nero | Atteso |
|---|---|
| contatto rosso | circa 12 V |
| contatto blu | tra 0 e 5 V, **mai 12** |

A spina staccata può restare qualche volt, che deve scendere da solo: noi abbiamo letto 3,8 V in discesa.

Poi stacca la spina, collega la **striscia originale** alla sua uscita e riaccendi: deve funzionare come prima.

## 7. Collegare la striscia RGBW

Questa parte è il nostro piano e **non è ancora stata provata**.

1. Sul lato striscia unisci i colori come sul lato box: rosso a +12 V, nero e giallo a GND, blu a **DIN**. Verifica le scritte sulla striscia, non fidarti dei colori dei suoi fili.
2. Metti il condensatore elettrolitico tra +12 V e GND **all'inizio della striscia**, a corrente staccata. Il lato con la fascia chiara è il negativo e va a GND: invertito può scoppiare.
3. Con tutte le strisce scollegate, carica il firmware RGBW dalla pagina `/aggiorna`: `update-0.10.1-rgbw.zip` dalle [Release](https://github.com/Gr3c0IT/syncbox-no-hdmi/releases). È fatto per 155 LED: per altri numeri leggi [come adattarlo](rgbw.md#adattarla-a-unaltra-tv).
4. Stacca la corrente, passa all'alimentatore da 12 V 5 A e innesta **entrambi** i connettori.
5. Accendi a luminosità bassa. Controlla che presa, connettori, fili e fusibile non scaldino.
6. Alza la luminosità per gradi. Al massimo, dopo 10 minuti, tra A e C vogliamo ancora almeno 11,4 V.

Quando i due connettori funzionano, si possono incollare affiancati, così si innestano per forza insieme.

## Tornare alla striscia originale

1. Stacca la corrente e scollega la RGBW.
2. Collega la striscia originale alla sua uscita.
3. Ricarica il firmware RGB: con quello RGBW i colori sono sbagliati.

Per togliere del tutto la modifica basta dissaldare i tre punti: A, C e pin 2.

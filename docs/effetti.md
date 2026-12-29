# Effetti per i giochi

[English](en/game-effects.md)

> [!WARNING]
> Questi effetti fanno lampeggiare la striscia. **Non usarli vicino a persone fotosensibili o con epilessia.** Sono spenti finché non si attivano.

Oggi funzionano con **GTA VI**. Il programma sulla TV guarda lo schermo e capisce che cosa succede nel gioco, senza mod, senza modificare la console e senza inviare immagini fuori dalla TV.

## Polizia

Il programma legge le stelle del livello di sospetto in alto a destra.

| Stelle | Nel gioco | Striscia |
|---|---|---|
| bianche fisse | la polizia ti insegue | rosso a sinistra e blu a destra, alternati una volta al secondo |
| rosse | ti ha perso e ti cerca nella zona | un respiro rosso lento ogni 4 secondi, poi tornano i colori del gioco |
| lampeggianti, bianche e grigie | sei fuori dalla sua vista, stanno per sparire | colori normali |
| nessuna | sei libero | colori normali |

## Esplosioni, sperimentali

Quando una luce calda si allarga di colpo, la striscia dà un impulso dello stesso colore che svanisce in circa mezzo secondo. Al massimo un impulso al secondo.

La taratura è provvisoria: si basa su **una sola esplosione**. Può mancarne altre o sbagliare. I lampi bianchi, come i fulmini, vengono solo annotati nel registro e non mostrati.

## Come funziona

**Non c'è un modello di intelligenza artificiale.** Sono regole scritte da noi, che girano sulla TV insieme al programma dei colori:

- **Stelle:** controlla i sei posti in alto a destra e confronta il colore di ognuno con lo sfondo intorno. Legge circa una volta al secondo, tre quando compaiono le stelle. Servono più letture concordi, così una sola immagine sbagliata non accende la sirena.
- **Esplosioni:** divide lo schermo in 32 x 18 caselle e cerca un aumento improvviso di luce calda. Scarta cambi di inquadratura, uscite dal nero e immagini isolate.
- **Solo dalla console:** nell'app già pronta gli effetti valgono per la console su HDMI2. Per un altro ingresso vedi la [guida della TV](../tv/README.md#ingressi-hdmi).

Le regole sono state tarate su immagini registrate dalla TV durante una partita e da video del gioco.

| Prova | Esito |
|---|---|
| Stelle su registrazioni | sequenza corretta, nessun falso inseguimento |
| Polizia in partita | sirena e respiro rosso visti sulla striscia |
| Esplosioni su 11,5 minuti di video | con le prime soglie: una vera riconosciuta e 20 false; con le soglie attuali, sugli stessi video: quella vera e nessuna falsa |

Non ancora provati: cinque o sei stelle, altre esplosioni, il filtro sull'ingresso della console in partita. Le registrazioni non sono pubblicate, perché contengono immagini del gioco.

## Attivarli

Dalla pagina della box, `http://IP-BOX`, aprire **Effetti nei giochi**: polizia, lampi ed esplosioni e intensità si regolano separatamente. La scelta fa parte del profilo in uso.

Per vedere la sirena senza giocare c'è `--fx-demo polizia`: vedi la [guida della TV](../tv/README.md).

## Idee per il futuro

**Niente di questo esiste ancora:**

- **Altri giochi:** ogni gioco mostra vita, danni o allarmi in modo diverso, quindi servono regole proprie per ciascuno.
- **Partite di calcio:** riconoscere il gol dal cambio del punteggio sullo schermo e accendere la striscia con i colori della squadra che ha segnato.
- **Un piccolo modello addestrato:** per ciò che le regole riconoscono male, come le esplosioni, si potrebbe addestrare un modello su molte immagini di ogni gioco o sport. Resta da verificare se la TV può farlo girare senza rallentare i colori.

Chi vuole aggiungere un gioco può partire da `tv/effetti.h` e `tv/stelle.h`. `tv/raccogli.py` registra le immagini dalla propria TV e `tv/rivedi.py` mostra quali effetti sarebbero partiti.

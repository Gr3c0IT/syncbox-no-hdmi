# Quali TV possono funzionare

[English](en/compatibility.md) · Situazione al 29/12/2026

**Android TV o Google TV è necessario, ma non basta.** Servono insieme:

1. Debug USB, quindi Android TV o Google TV;
2. processore MediaTek con il servizio `vendor.mediatek.hardware.capture`;
3. la libreria `libthal_display.so`, che [un altro progetto](https://github.com/PatrikTheDev/HyperionCapture/blob/main/docs/mediatek-tv/findings.md) descrive come componente di TCL;
4. un firmware che lasci usare il servizio al Debug USB.

La marca da sola non dice abbastanza: contano modello e versione del firmware.

## Provata da noi

| TV | Esito |
|---|---|
| **TCL 55C7K**, Android 14, firmware `UTT2.250416.001` AU02 | funziona senza root, anche con una Xbox in 4K a 120 Hz |

## Riferite da altri

Usano lo stesso processore o servizio, **con altri programmi**. Nessuna di queste è stata provata con `tvambi`.

| TV | Che cosa riferiscono | Fonte |
|---|---|---|
| TCL 55C7L, Android 14 | stesso servizio, senza root, HDMI compreso | [HyperionCapture](https://github.com/PatrikTheDev/HyperionCapture/blob/main/docs/mediatek-tv/findings.md) |
| TCL C7K, Android 14 | stessa libreria, senza root, con YouTube | [Universal Ambient Light](https://github.com/vasmarfas/universal-ambient-light) |
| TCL C6K, Android 14 | stessa libreria, ma **con root** | [Universal Ambient Light, PR 73](https://github.com/vasmarfas/universal-ambient-light/pull/73) |
| Xiaomi TV S Pro Mini LED 65 (2026), Android 14 | senza root, HDMI compreso, ma con **un altro servizio** (`IRender`): `tvambi` andrebbe adattato | [xiaomi-tv-govee-ambilight](https://github.com/fvnttm/xiaomi-tv-govee-ambilight) |

## Probabili, da verificare

**TCL con lo stesso firmware del nostro.** Clean Your TV elenca `UTT2.250416.001` AU02 anche su [altri modelli TCL](https://github.com/Gathin23/cleanyourtv/blob/main/examples/README.md), fra cui C6K, C7L, C745, C765, C845, C855, C89K, Q7C e Q7D Pro. È un buon indizio, non una prova. Attenzione: lo stesso 55C7K esiste anche con Android 12, che non abbiamo provato.

**TCL C8L.** La libreria [risulta presente](https://github.com/vasmarfas/universal-ambient-light/issues/69), ma non abbiamo trovato la conferma che la cattura funzioni.

## Possibili solo dopo un adattamento

Clean Your TV riporta la stessa piattaforma MediaTek, chiamata `merak`, su alcune TV **Hisense** (65U7ESG, 65U86LUA), **Sony** (BRAVIA AE2), **Xiaomi** (TV A Pro 43), **JVC**, **Skyworth/Motorola**, **Impex**, **Challenger** e **Síragon**. Per queste non abbiamo trovato prove di cattura. Probabilmente manca la libreria usata da `tvambi`.

Per Philips, Sharp e altre marche con Google TV su MediaTek non abbiamo trovato prove in nessun senso.

## Escluse con questo programma

- **Samsung** (Tizen), **LG** (webOS), **Roku**, **Vizio** e **Hisense con VIDAA**: non sono Android TV. Per Samsung e LG esistono [altri sistemi](../README.it.md#confronto-con-altri-sistemi).
- Android TV e box con processore non MediaTek, per esempio Amlogic o Realtek.
- MediaTek più vecchi con `libthal_capture.so`: richiedono root e un altro programma.

## Controllare la propria TV

Accendere il Debug USB sulla TV, poi dal PC:

```bash
cd tv
./controlla_tv.sh IP-TV
```

Il controllo è in sola lettura: non installa, non copia e non cambia nulla sulla TV, e non legge lo schermo. Il risultato migliore è **possibile**. Per sapere se funziona serve la [prova vera](../tv/README.md#2-compilare-e-provare).

Il controllo è stato provato solo al PC con risposte simulate. Se funziona su un altro modello, segnalare marca, modello, versione di Android ed esito: così l'elenco cresce con dati reali.

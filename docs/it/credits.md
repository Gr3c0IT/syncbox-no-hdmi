# Crediti e licenze

[English](../en/credits.md)

| Progetto | Che cosa usiamo | Licenza |
|---|---|---|
| [vevsvevs/action-hdmi-syncbox](https://github.com/vevsvevs/action-hdmi-syncbox), commit 2786fc5 | base di `firmware/bk7238/`, modificata | [MIT](../../LICENSES/action-hdmi-syncbox-MIT.txt), (c) 2026 matiserv |
| [matiserv/action-hdmi-sync-box](https://github.com/matiserv/action-hdmi-sync-box), commit ff67443 | componente ESPHome originale; immagini e script di `firmware/esp32/`, identici ai suoi; console dell'ESP32 portata nel modulo Wi-Fi; studio della scheda | [MIT](../../firmware/esp32/LICENSE), (c) 2026 matiserv |
| [vasmarfas/universal-ambient-light](https://github.com/vasmarfas/universal-ambient-light) | lettura dello schermo in `tv/tvambi.c`, vedi sotto | solo uso non commerciale, con [permesso](../../tv/licenses/UAL-permission-syncbox-no-hdmi.md) |
| [Aymendje/s06-t1-3s-esphome](https://github.com/Aymendje/s06-t1-3s-esphome) | metodo di scrittura a 256 byte in `tools/bk7238.py` | [MIT](../../LICENSES/s06-t1-3s-esphome-MIT.txt), (c) 2026 Aymen Djellal |
| [Espalexa](https://github.com/Aircoookie/Espalexa) | testi del protocollo Hue in `alexa_hue.h` | [MIT](../../LICENSES/Espalexa-MIT.txt), (c) 2017 Christian Schwinne |

## Universal Ambient Light

La lettura dello schermo in `tv/tvambi.c` deriva da **[Universal Ambient Light](https://github.com/vasmarfas/universal-ambient-light)**, (c) 2026 vasmarfas, e dal **server MTK AIDL originale di LorexIQ** ([#73](https://github.com/vasmarfas/universal-ambient-light/pull/73)). Il file è riscritto, ma la funzione `load_capture()` segue da vicino `mtk_aidl_capture_server.c`: la firma ricostruita di `thal_capture_do_capture_window`, i suoi parametri, il codice delle sorgenti protette, l'avvio dei thread binder e la riduzione dei messaggi di log. Alcune righe coincidono.

Siamo partiti dal commit 744921b, precedente alla [#82](https://github.com/vasmarfas/universal-ambient-light/pull/82): non usiamo le modifiche di quella proposta.

vasmarfas ci ha dato il permesso di usare, modificare e distribuire quel codice in questo progetto per **scopi non commerciali** ([#83](https://github.com/vasmarfas/universal-ambient-light/issues/83)). Il permesso vale per `tv/tvambi.c`, per il programma compilato e per l'app del TCL. Chi li riceve può scaricarli, copiarli, compilarli, installarli, usarli e modificarli per uso personale e non commerciale.

I testi completi vanno tenuti insieme a ogni copia, sorgente o compilata: [permesso per questo progetto](../../tv/licenses/UAL-permission-syncbox-no-hdmi.md), [condizioni originali del codice usato](../../tv/licenses/UAL-legacy-LICENSE.txt), [licenza attuale di Universal Ambient Light](../../tv/licenses/UAL-LICENSE.txt). `tv/tcl/build.sh` li mette anche dentro l'APK.

Zone, mappa, bande nere, effetti e app per la Fire Stick sono codice nostro, sotto licenza MIT.

## Clean Your TV

[Clean Your TV](https://github.com/Gathin23/cleanyourtv) di **Gathin23** ([sito ufficiale](https://cleanyour.tv), licenza MIT, (c) 2026 Gathin) toglie app superflue e pubblicità dalle Android TV tramite ADB. Lo abbiamo usato per ripulire il TCL delle prove, prima di questo progetto, e il suo elenco di TV ci è servito per la [compatibilità](compatibility.md).

Non contiene la lettura dei colori e qui non c'è suo codice: **non è necessario** per far funzionare la striscia. I due progetti usano lo stesso accesso, il Debug USB.

## Progetti simili consultati

[HyperionCapture](https://github.com/PatrikTheDev/HyperionCapture) di PatrikTheDev e [xiaomi-tv-govee-ambilight](https://github.com/fvnttm/xiaomi-tv-govee-ambilight) di fvnttm, entrambi MIT, documentano la lettura dello schermo su altre TV MediaTek. Li citiamo per la compatibilità; non ne usiamo il codice.

## Che cosa serve per compilare, non incluso qui

| Progetto | Licenza |
|---|---|
| [ESPHome](https://github.com/esphome/esphome) | parte C++ GPLv3, resto MIT |
| [LibreTiny](https://github.com/libretiny-eu/libretiny) | MIT |

Chi distribuisce un firmware BK7238 già compilato deve rispettare anche la GPLv3 di ESPHome, che comprende l'obbligo di fornire i sorgenti. I file nelle [release](https://github.com/Gr3c0IT/syncbox-no-hdmi/releases) sono quindi accompagnati dai sorgenti esatti della compilazione e dai testi delle licenze. Contengono anche le librerie radio di Beken, produttore del chip, disponibili solo già compilate tramite LibreTiny e senza una licenza complessiva.

## Firmware originale

Il firmware di fabbrica della box appartiene al produttore e non è distribuito qui. Ognuno conserva [il proprio backup](backup.md).

# TV programs

`tvambi` reads the screen edges and sends the colors to the box over Wi-Fi, without root. **Tested only on a TCL 55C7K with Android 14.**

**Setup guide:** [English](../docs/en/tv.md) · [Italiano](../docs/it/tv.md)

| File | Use |
|---|---|
| `tvambi.c` and the `.h` files | the program for the TV |
| `check_tv.sh` | read-only check of your TV |
| `build.sh`, `tv.sh` | build and start it from a computer |
| `zone-map.json` | example zone map, used until the box provides its own |
| `licenses/` | Universal Ambient Light permission and licenses, to keep with `tvambi` |
| `tcl/` | Colori LED TV app: starts `tvambi` when the TV turns on |
| `firestick/` | Colori LED app for the Fire Stick, optional |
| `receiver.py` | simulated box on a computer, to test the TV without a strip |
| `test_tvambi.py`, `test_effects.py` | automatic tests, run on a computer |
| `record.py`, `replay.py` | recordings used to tune the game effects |

`tvambi.c` contains code from Universal Ambient Light, for noncommercial use only: see [credits](../docs/en/credits.md#universal-ambient-light).

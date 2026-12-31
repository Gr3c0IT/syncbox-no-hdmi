# Game effects

[Italiano](../it/game-effects.md)

> [!WARNING]
> These effects flash the strip. **Do not use them around people with photosensitivity or epilepsy.** They are off until you turn them on.

Today they work with **GTA VI**. The program on the TV looks at the screen and works out what is happening in the game: no mods, no changes to the console, and no pictures sent outside the TV.

## Police

The program reads the wanted stars in the top right corner.

| Stars | In the game | Strip |
|---|---|---|
| steady white | the police are chasing you | red on the left and blue on the right, alternating once per second |
| red | they lost you and are searching the area | a slow red pulse every 4 seconds, with the game's colors in between |
| flashing white and gray | you are out of sight and the stars are about to go | normal colors |
| none | you are free | normal colors |

## Explosions, experimental

When a warm light spreads suddenly, the strip gives a pulse of the same color that fades in about half a second. At most one pulse per second.

The tuning is provisional: it is based on **a single explosion**. It can miss others or get it wrong. White flashes, such as lightning, are only written to the log and not shown.

## How it works

**There is no AI model.** These are rules we wrote, running on the TV together with the color program:

- **Stars:** it checks the six star positions and compares the color of each one with the background around it. It reads them about once per second, and three times per second once stars appear. Several readings must agree, so one bad picture does not start the siren.
- **Explosions:** it divides the screen into 32 x 18 cells and looks for a sudden increase in warm light. It rejects camera cuts, fades from black and single odd pictures.
- **Console only:** in the ready-made app, effects apply to the console on HDMI2. For another input see the [TV guide](tv.md#hdmi-inputs).

The rules were tuned on pictures recorded from the TV during a play session and from videos of the game.

| Test | Result |
|---|---|
| Stars on recordings | correct sequence, no false chases |
| Police while playing | siren and slow red pulse seen on the strip |
| Explosions on 11.5 minutes of video | with the first thresholds: one real explosion found and 20 false ones; with the current thresholds, on the same videos: the real one and no false ones |

Not tested yet: five or six stars, other explosions, and the console input filter while playing. The recordings are not published because they contain pictures of the game.

## Turn them on

On the box page, `http://BOX-IP`, open **Game effects**: police, flashes and explosions, and intensity have separate settings. They are saved as part of the active profile.

To see the siren without playing, use `--fx-demo polizia`: see the [TV guide](tv.md).

## Ideas for the future

**None of this exists yet:**

- **Other games:** each game shows health, damage or alerts in its own way, so each one needs its own rules.
- **Football matches:** spot a goal from the score changing on screen and light the strip in the colors of the team that scored.
- **A small trained model:** for things that rules recognize poorly, such as explosions, a model could be trained on many pictures of each game or sport. Whether the TV can run one without slowing the colors down still has to be checked.

To add a game, start from `tv/effects.h` and `tv/stars.h`. `tv/record.py` records pictures from your own TV, and `tv/replay.py` shows which effects would have been triggered.

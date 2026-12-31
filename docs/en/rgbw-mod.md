# RGBW mod: one plug for the box and the strip

[Italiano](../modifica-rgbw.md)

This mod brings everything an SK6812 RGBW strip needs out of the box on a single cable: fused +12 V, ground and data. You no longer need a second power supply. The original output stays where it is, and no component on the board is replaced.

<img src="../immagini/modifica-rgbw/steps-en.webp" width="560" alt="Animation on a real photo of the board. One at a time it lights up the ground wire to pad C, the +12 V wire through the fuse to pad A, and the data wire through the resistor. Then the board turns over and the data wire reaches pin 2 of the LED output, on the front">

*Animation drawn over real photos of our board. On the front the pin is the right one, but the wire's path is approximate. The gray box covers the serial number; the dark green edge is an area the photos do not show.*

## Where we are

As of 31 December 2026, on a single box with board `A4E32MGS02KR_V5`.

| Test | Status |
|---|---|
| Pads and pins identified with a multimeter | ✅ done |
| Cable, fuse, resistor and soldering on the board | ✅ done |
| First power-on with the original supply, no strips | ✅ 12.11 V on the +12 V line |
| Electrolytic capacitor at the start of the strip | ⏳ to be fitted together with the strip |
| Voltage on the data wire of the new connector | ⏳ to be measured |
| Original strip after the mod | ⏳ to be tested |
| Real RGBW strip, 5 A supply and 2.6 A continuous | ⏳ to be tested |
| RGBW firmware on a real box | ⏳ to be tested |

**The wiring is in place, but it has not lit an RGBW strip yet.** If you build it now, you are experimenting along with us.

## Safety

- Always work with the power plug, HDMI and strips **disconnected**. After unplugging, wait until the voltage drops below 0.1 V: the capacitors stay charged for a while and also upset resistance readings.
- **The red contact of the new connector carries 12 V whenever the box is powered**, even with the lights off. Cover it when it is not in use.
- **Do not plug the new connector into a fan, a motherboard or another power supply.** It looks like a fan connector, but the pinout is different.
- Never use mains connectors, such as the three-pin ones on PCs: someone could plug 230 V into them.
- Connect one strip at a time, either the original or the RGBW, never both.
- The mod probably voids the warranty, and a mistake can ruin the box. [Back up both chips](backup.md) first.

## Wiring diagram

<img src="../immagini/modifica-rgbw/schema-en.svg" width="100%" alt="Wiring diagram: +12 V from pad A to the 5 A fuse and the red wires; ground from pad C to the black and yellow wires; data from pin 2 to the 453 ohm resistor and the blue wires. A 1000 microfarad capacitor sits between +12 V and ground at the start of the strip">

| Cable wire | Function | Path |
|---|---|---|
| red | +12 V | pad **A** (back), fuse, connector |
| black + yellow | ground | pad **C** (back), connector |
| blue | data | **pin 2** of the LED output (front), 453 ohm, connector |

The strip current does not flow through the thin traces on the board: +12 V and ground are taken at the pins of the POWER jack. The jack itself has not been tested under load yet.

## Parts

| Part | What we used | Notes |
|---|---|---|
| Cables | 2 identical 4-pin PWM fan extensions | you need two in parallel, see below |
| Fuse | 5 A **mini** automotive blade fuse, 4 mm thick | 4 A is even better; no more than 5 A |
| Resistor | 453 ohm, salvaged SMD | anything from 220 to 470 ohm is fine |
| 0.5 mm² wire | white | +12 V and ground |
| 0.3 mm² wire | white | data |
| Enameled wire | 0.1-0.2 mm | from pin 2 to the back, data only |
| Insulation | Kapton tape, heat-shrink tubing, cable tie | |
| Electrolytic capacitor | 1000 µF, 16 V or more | at the start of the strip, not inside the box |
| Power supply | 12 V, 5 A, center positive | with short-circuit and overload protection; **only needed for the RGBW strip** |
| Strip | SK6812 RGBW 12 V, 60 LEDs/m, one chip per LED | see the [RGBW guide](rgbw.md) |

**Why two cables.** At 12 W/m, 2.6 m of strip draw at most about 31 W, or 2.6 A. The contacts of these connectors are rated for about 3 A: a single one would be at its limit, while two share the current. On our red wire we measured a 44.5 mV drop at 1 A over 24 cm, connector included.

**Why a 5 A fuse.** It protects the wires from a short circuit; it does not limit consumption. It matches the supply's own current, so the supply needs its own protection too.

## 1. Find the solder points

### Back: +12 V and ground

Look at the back of the board with the HDMI ports at the top. Near the POWER jack there are three pads in a row.

<img src="../immagini/modifica-rgbw/pads-en.webp" width="800" alt="Back of the board near the POWER jack: from the left, pad C, ground; pad B, ground, to be left free; pad A, +12 V. Capacitor 3C3 is next to A">

| Measurement, box unplugged | On our board |
|---|---|
| center pin of the jack to A | 0.3 ohm |
| HDMI shell to B, HDMI shell to C | 0.4 ohm |
| B to C | 0.2 ohm |
| A to C | 0.73 Mohm |

With the original supply plugged in, we read 12.08 V between A (positive) and C. **If your values do not match, stop:** you may have a different revision.

### Front: data

Turn the board over, with HDMI on the left and hole H4 on the right. Count the four contacts of the LED output **from the right**.

<img src="../immagini/modifica-rgbw/pin2-en.webp" width="800" alt="Front of the board above the LED output: from the right, pin 1 ground, pin 2 data, pin 3 12 volt enable, pin 4 switched +12 volt, with hole H4 on the right">

Pin 2 should read about 0.3 ohm to the second contact from the right inside the socket, and must not be shorted to pins 1 and 3. **Pin 4 can carry 12 V:** a bridge to the data line would ruin the board or the strip.

## 2. Make the cable

<img src="../immagini/modifica-rgbw/cable-en.webp" width="900" alt="Four photos: the PWM fan extension; the two socket ends side by side; wires joined color with color; the finished cable, 24 cm long, with three 7.5 cm white wires">

1. Cut two identical extensions in half. The halves with **sockets** go to the box, those with **pins** to the strip, so the live contacts stay covered.
2. Join the two socket halves, color with color.
3. Solder on the white wires: 0.5 mm² to **red**, 0.5 mm² to **black and yellow together**, 0.3 mm² to **blue**. Slide the heat-shrink on before soldering.
4. Mark the three white wires straight away, because they look the same. We used a red mark for +12 V, a blue pen mark for **ground** and no mark for data. A written label is clearer.
5. Check continuity: each white wire must beep with its own sockets on **both** connectors, and with nothing else.

Fan wire colors can vary between manufacturers. Trust the multimeter, not the color.

## 3. Fit the fuse

<img src="../immagini/modifica-rgbw/fuse-en.webp" width="800" alt="5 A mini blade fuse with the red-marked +12 V wire soldered to one leg; the other leg is still free and goes to pad A">

1. Solder the +12 V wire from the connector to one leg. The fuse has no polarity.
2. Solder a new 0.5 mm² wire, about 10 cm long, to the other leg.
3. Heat each leg for no more than 2-3 seconds, holding it with tweezers close to the plastic: heat can ruin the fuse.
4. Cover each leg with its own heat-shrink, right up to the plastic.
5. Check that the two wires still beep together.

## 4. Solder to the board

<img src="../immagini/modifica-rgbw/inside-en.webp" width="900" alt="Back of the board after the mod, with labels: ground wire to pad C, +12 V wire to the fuse and then pad A, data wire to the 453 ohm resistor, enameled wire going round the edge to pin 2">

*Photo taken before insulating the bare joints. Cover them with Kapton before closing the box.*

1. **Ground to C.** It draws a lot of heat: use a wide tip, about 370 °C, and flux.
2. **+12 V to A**, from the wire coming out of the fuse. No bridge to B, which is ground, and no contact with 3C3.
3. **Data**, as described below.
4. Hold the fuse down with Kapton, away from the thermal pad.

### The data line

<img src="../immagini/modifica-rgbw/data-en.webp" width="800" alt="Close-up of the data line: from the board edge the enameled wire runs down to the 453 ohm resistor, where the white data wire starts. The thermal pad is on the right">

1. Strip about 1 mm of enamel, tin the tip and solder it to pin 2, behind the socket.
2. Take the wire round the edge of the board and fix it flat. It must not pass under a screw or where the case pinches.
3. On the back, rest the resistor on a small piece of Kapton. It goes **in series**: one end to the enameled wire, the other to the white data wire. Never to ground.
4. Cover the resistor and anchor the white wire, so that a tug does not reach pin 2.

## 5. Cable exit and closing the box

<img src="../immagini/modifica-rgbw/exit-en.webp" width="800" alt="Slot in the short side of the case, next to the POWER jack: only the three white wires go in, the black cable stays outside">

1. Cut a slot in the short side of the case, next to the POWER jack.
2. Bring in only the three white wires and tighten a cable tie **inside**, as strain relief.
3. **Cover the bare parts on A, on C and on the resistor with Kapton.** The lid has an aluminum plate that can short them together.
4. Put the thermal pad back in place. We measured 5 mm between board and lid: the lid must close without pressing on the fuse.

## 6. Checks before power-on

Everything disconnected, capacitors discharged:

| Between | Expected |
|---|---|
| A and C | hundreds of kohm. Ours: 280 to 320 kohm after the mod |
| red and black contacts of the connector | same as above, never a few ohms |
| red contact and A | beeps |
| black and yellow contacts, and C | beeps |
| blue contact and pin 2 | about 453 ohm: **no beep**, and that is normal |
| blue contact and pins 1, 3 and 4 | no beep |
| blue contact and red contact | no beep |

Always read the unit on the display: 224 kohm is fine, 224 ohm is a fault.

**First power-on**, with the original supply and **no strips**. If anything smells, smokes or gets hot, unplug at once.

| DC voltage, black probe on the black contact | Expected |
|---|---|
| red contact | about 12 V |
| blue contact | between 0 and 5 V, **never 12** |

A few volts may remain after unplugging and must fall on their own: we read 3.8 V, dropping.

Then unplug, connect the **original strip** to its own output and power on again: it must work as before.

## 7. Connect the RGBW strip

This part is our plan and **has not been tested yet**.

1. On the strip side, join the colors as on the box side: red to +12 V, black and yellow to GND, blue to **DIN**. Check the markings on the strip; do not trust the colors of its wires.
2. Fit the electrolytic capacitor between +12 V and GND **at the start of the strip**, with the power off. The side with the light stripe is negative and goes to GND: fitted backwards it can burst.
3. With all strips disconnected, load the RGBW firmware from the `/aggiorna` page: `update-0.10.1-rgbw.zip` from [Releases](https://github.com/Gr3c0IT/syncbox-no-hdmi/releases). It is built for 155 LEDs: for other numbers see [how to adapt it](rgbw.md#adapting-it-to-another-tv-size).
4. Unplug, switch to the 12 V 5 A supply and plug in **both** connectors.
5. Power on at low brightness. Check that jack, connectors, wires and fuse stay cool.
6. Raise the brightness step by step. At maximum, after 10 minutes, we want at least 11.4 V between A and C.

Once both connectors work, you can glue them side by side so that they always go in together.

## Going back to the original strip

1. Unplug the power and disconnect the RGBW strip.
2. Connect the original strip to its own output.
3. Load the RGB firmware again: the RGBW one shows wrong colors.

To remove the mod completely, unsolder the three points: A, C and pin 2.

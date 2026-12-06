# Light one Z550M on the bench

Build A, step 1. One Philips Z550M, driven by the Arduino Uno, wired the way the Philips data sheet draws it. 4 December 2026.

Based on the Philips data sheet itself: [page 1](philips-z550m-datasheet-p1.png), [page 2](philips-z550m-datasheet-p2.png).

## What the data sheet tells us

The Z550M is easier to drive than a Nixie, and safer to drive from an Arduino.

- **The anode sits at ground, the cathode goes negative.** One common cathode, one anode, and ten small "starter" electrodes, one behind each digit. Philips grounds the anode and feeds the cathode from a negative supply through a resistor Rk.
- **The Arduino only ever touches 0 V and 5 V.** All ten starters sit at the anode's potential (0 V). To pick a digit, raise its starter by at least 5 V. That digit strikes on the next rise of the supply. Philips: the common starter bias must stay within ±5 V of the anode.
- **The supply must be unsmoothed rectified AC, not DC.** The glow has to go out on every cycle so the next digit can take over. A steady DC supply (an ordinary Nixie boost module) locks one digit on. That rules out the usual HV module on its own; see "Why not an HV module?" below.
- **Values from the sheet:** transformer 110 V eff per half, full-wave; Rk 6.8 kΩ; Rst (each starter resistor) 330 kΩ, allowed 100–470 kΩ; 32,000 pF (0.033 µF) across the tube; burning voltage 84 V; cathode current 4 mA typical, 6 mA max; supply 90–150 V eff unsmoothed.
- **Strike levels** (Dance, via dos4ever, already in our emulator): about 105 V with a starter primed, about 135 V with none.

### Pinout

Looking at the pins from below. Pin 1 sits directly behind the digit 0 (Philips: within 3°), so find the 0 through the dome and pin 1 is under it. Numbers run clockwise from there, seen from below.

| Pin | Electrode | Goes to |
|---|---|---|
| 1 | st0 | 330 kΩ → D2 |
| 13 | st1 | 330 kΩ → D3 |
| 12 | st2 | 330 kΩ → D4 |
| 11 | st3 | 330 kΩ → D5 |
| 9 | st4 | 330 kΩ → D6 |
| 8 | st5 | 330 kΩ → D7 |
| 7 | st6 | 330 kΩ → D8 |
| 5 | st7 | 330 kΩ → D9 |
| 4 | st8 | 330 kΩ → D10 |
| 2 | st9 | 330 kΩ → D11 |
| 10 | anode (a) | Arduino GND, and bridge + |
| 3 | cathode (k) | 6.8 kΩ (Rk) → bridge − |
| 6 | i.c. (internal) | **nothing** |

Mounted with pin 1 at the top, 0 reads at the top, as we decided.

If you get two starters swapped, the only effect is the wrong digit lighting. Pins 10 and 3 are the ones that must be right.

## The circuit

```
[wall outlet] → [12 V AC wall adapter] → 12 V winding ┐
                (sealed, UL-listed)                   [small transformer, backwards]
                                       115 V winding ┘
                                         │        │
                                       ~ │        │ ~
                                     [ bridge rectifier ]   (no smoothing capacitor)
                                       + │        │ −
                                         │        ├── 470 kΩ bleeder ── back to +
                                         │        │
  Arduino GND ───────────────────────────┤        └── 6.8 kΩ (Rk) ──┐
                                         │                          │
                               tube pin 10 (anode)        tube pin 3 (cathode)
                                         └──── 0.033 µF 630 V ──────┘

  Arduino D2 … D11 ── 330 kΩ each ── tube starters st0 … st9
```

In words:

1. The wall adapter's 12 V AC goes into the transformer's 12 V winding.
2. The transformer's 115 V winding goes to the two "~" pins of the bridge rectifier.
3. Bridge **+** goes to tube pin 10 (anode) and to Arduino GND.
4. Bridge **−** goes through the 6.8 kΩ Rk to tube pin 3 (cathode).
5. 0.033 µF across pin 10 and pin 3. 470 kΩ bleeder across bridge + and −.
6. Each starter goes through its own 330 kΩ to its Arduino pin.

It's the Philips circuit with two changes. A bridge replaces their centre-tapped transformer (same full-wave result, 120 pulses a second on US mains). And the "transformer" is two in a row: a wall adapter (which keeps mains off the bench) and a small transformer turned round to step back up.

### Why this is safe enough for a first bench test

- **Nothing on the bench touches mains.** Mains stays inside a sealed, UL-listed wall adapter. You never wire anything to a plug.
- **The high voltage is isolated** from mains and from earth, by two transformers in a row.
- **It can't give much current.** A 1 VA transformer can deliver roughly 10 mA at 115 V. That still hurts, and it's still treated as live, but it is nothing like mains.
- **The Arduino is protected.** Every wire from the tube to the Arduino goes through 330 kΩ. Even wired wrong, that caps the current into an Arduino pin at about half a milliamp.
- **One switch kills it.** The wall adapter goes into a switched power strip. That switch is the HV switch.

### Why not an HV module?

A standard isolated, current-limited HV module (the NCH6100HV kind) gives smooth DC, and the Z550M needs the supply to drop to zero every cycle. Using one would mean adding a high-voltage switch to chop it, and because the tube's anode has to sit at the Arduino's ground, the module would have to float on its own battery with an optocoupler driving the switch. That's more parts and more ways to get it wrong for a first light. The AC chain above gives what Philips designed for with fewer parts. A chopped-DC version is worth building later if Aaron's module works that way (his "70 Hz half-wave" suggests it does).

## Shopping list

US sellers only. Prices are rough, as of 4 December 2026; check at checkout. Digi-Key and Mouser ship from the US; some items carry a tariff surcharge that shows in the cart (Jameco adds 23% on some parts).

| # | What | Qty | Example | Rough price |
|---|---|---|---|---|
| 1 | **12 V AC wall adapter, AC output** (not DC!), 0.5–1 A, UL-listed | 1 | [Triad WAU12-1000 at Digi-Key](https://www.digikey.com/en/products/detail/triad-magnetics/WAU12-1000/4915292) (Jameco lists it at $22.50 but with an 18-week lead time), or any "12V AC to AC adapter" on Amazon | $12–25 |
| 2 | Barrel jack to screw terminal, 5.5 × 2.1 mm, female | 1 | Amazon multipack | $6 |
| 3 | **Small transformer, 115 V : 12 V, 1–2 VA**, PCB or chassis | 1 | [Zettler BV301S12010](https://www.digikey.com/en/products/detail/zettler-magnetics/BV301S12010/18880393) (1 VA, 12 V, 83 mA) or [Signal PC-12-100](https://www.digikey.com/en/products/detail/signal-transformer/PC-12-100/952973) | $6–12 |
| 4 | **Second transformer, 115 V : 15 or 16 V, 1–2 VA**, same family | 1 | Same series at Digi-Key or Mouser | $6–12 |
| ~~5~~ | ~~Bridge rectifier~~ **Have:** RadioShack 276-1114 rectifier diodes, 1.5 A 1000 V, two packs of 3. Four make the bridge. Check the bag or the diodes say 1000 V (1N5399) first. | — | | $0 |
| 6 | 330 kΩ resistors, ¼ W metal film | 10 + spares | | $1–2 |
| ~~7~~ | ~~6.8 kΩ (Rk)~~ **Have:** two RadioShack 3.3 kΩ in series = 6.6 kΩ, close enough | — | | $0 |
| ~~8~~ | ~~8.2 kΩ and 10 kΩ~~ **Have:** 4.7 kΩ + 3.3 kΩ in series = 8.0 kΩ, and the 10 kΩ | — | | $0 |
| ~~9~~ | ~~470 kΩ bleeder~~ **Have:** RadioShack 1 MΩ, or two in parallel (500 kΩ) | — | | $0 |
| 10 | 0.033 µF film capacitor, 630 V | 2 | WIMA, Kemet or Vishay film at Digi-Key/Mouser | $1–3 |
| 11 | **Pin receptacles for the tube's 1 mm pins** | 20 | Mill-Max solder-cup receptacles, e.g. [0375-0-67-80-02-27-10-0](https://www.digikey.com/en/products/detail/mill-max-manufacturing-corp/0375-0-67-80-02-27-10-0/3045379) (takes 1.02–1.27 mm pins). Check the range covers 1.0 mm before ordering. | $10–15 |
| 12 | Perfboard (for the HV side and the tube) | 2 | Amazon | $5 |
| 13 | Screw terminal blocks, 2-pole, 5 mm | 6 | Amazon pack | $6 |
| 14 | Mini-grabber test leads for the multimeter | 1 set | Amazon | $10–15 |
| 15 | Clear plastic box or lid to cover the HV side | 1 | Any | $5–8 |
| 16 | Switched power strip | 1 | Probably have one | $0–10 |
| 17 | USB power bank or phone charger for the Uno | 1 | Probably have one | $0 |
| 18 | 10 LEDs (dry run). **Have** the 1 kΩ resistors (blue metal-film strip) | 10 | Amazon LED assortment, if you have no LEDs | $0–6 |

Total: roughly $70–125 after what you have.

### What you already have (checked from photos, 6 December 2026)

| Part | Use it? |
|---|---|
| Arduino Uno | **Yes.** This is the board for the test. |
| Arduino 101 (Intel) | **No.** Its pins give 3.3 V, and the tube needs the chosen starter raised by at least 5 V. |
| Grove Base Shield | Not needed. Wire straight to the Uno's headers. |
| YX640 adjustable regulator (0–30 V, with display) | **Not for this.** It's a low-voltage DC supply. Keep it away from the HV side. |
| RadioShack 276-1114 diodes, 1.5 A 1000 V (6) | **Yes:** the bridge (item 5). |
| RadioShack 1N4003 diodes, 200 V (2) | **Not on the HV side.** The supply can reach about 200 V peak with no load, so 200 V diodes have no margin. |
| 5.1 V zener diodes, 1N4733A (2) | Not needed. |
| 3.3 kΩ, 4.7 kΩ, 10 kΩ, 1 MΩ (RadioShack carbon film) | **Yes:** Rk, the lower-current options, the bleeder (items 7–9). |
| 100 kΩ (RadioShack, 5) | Not as starter resistors. 100 kΩ is Philips's absolute minimum and there are only five; buy the 330 kΩ. |
| 1 kΩ (RadioShack and the blue strip) | **Yes:** the LED dry run. |
| 10 Ω, 100 Ω, 220 Ω, 470 Ω | Not needed. |

Total before this check: roughly $75–135.

Why two transformers (items 3 and 4)? They give two supply voltages to compare. My estimate is about 100 V eff (140 V peak) from the 12 V one, inside Philips's 90–150 V range, and about 80 V eff (110 V peak) from the 16 V one, close to what Aaron wrote. The real figures depend on the parts, so you'll measure them in step 3.

**Don't use** a DC wall adapter for item 1 (the transformer needs AC), a Nixie boost module on its own, or any transformer salvaged from a microwave, neon sign or appliance.

## Test plan

Before you start: tools you have (multimeter, soldering iron, breadboard, Uno, MacBook), the sketch [`z550m_single.ino`](z550m_single/z550m_single.ino).

**House rules while HV is connected**

- Power strip off = HV off. Arduino power is separate.
- Order: **Arduino on first, HV last. HV off first, Arduino last.**
- Hands off the HV side when the strip is on. Clip one meter lead on before switching on; touch the other with one hand only.
- After switching off, wait 10 seconds and check 0 V across bridge + and − before touching anything.
- HV side on perfboard with screw terminals, not on the breadboard, and under the clear cover. Only the 330 kΩ starter lines go to the breadboard.
- Don't solder to the tube's pins; it uses receptacles. Don't bend the pins.

### Step 0. Look at the tube
Pick a used tube, not one of the NOS ones. The getter flash inside the dome should be silvery. If it's milky white, the tube has let air in and won't light; set it aside.

### Step 1. Dry run with LEDs (no HV)
Upload the sketch from the Mac. Put an LED and 1 kΩ from each of D2–D11 to GND. You should see one LED at a time, stepping 0 to 9 once a second. In the Serial Monitor (9600 baud), type `7`: only D9's LED lights. Unplug.

### Step 2. Build the tube board (no HV)
Solder 13 receptacles in the B13B circle on perfboard (or wire them flying, insulated, if the circle's hard to lay out). Add the 330 kΩ resistors on the tube board, right at the starter receptacles, so that only the low-voltage ends leave the board. Add Rk (two 3.3 kΩ in series), the 0.033 µF, and terminals for anode and cathode. Label pin 1. Check with the meter: each starter terminal to its Arduino-side end reads 330 kΩ, and nothing is shorted to anything else.

### Step 3. Build the supply and measure it (no tube, no Arduino)
Wire adapter → transformer (12 V winding) → bridge, with the bleeder. Start with the **12 V** transformer (item 3).
Switch on, then measure:

| Reading | Meter setting | Expect | Stop if |
|---|---|---|---|
| Wall adapter output | AC V | 12–16 V | |
| Transformer 115 V winding | AC V | 90–130 V | above 140 V |
| Bridge + to − | DC V | about 0.9 × the AC figure | |

Switch off, wait, check 0 V. Write the numbers down. Repeat with the **16 V** transformer and write those down too.

### Step 4. First light
1. Tube out. Wire bridge + to the tube board's anode terminal and to Arduino GND; bridge − to Rk; starter lines to D2–D11.
2. Power the Uno from the **power bank**, not the Mac, for this first time. It starts the lamp test.
3. Insert the tube, pin 1 at the top.
4. Switch on the HV. You should see 0, 1, 2 ... 9 step round once a second.
5. Switch off HV, then Arduino.

If it stays dark: check the anode/cathode wiring (pins 10 and 3), then the bridge's DC reading. If one digit never lights, it may be a worn digit; note which. If it lights a random digit or flickers between two, note it and go on to step 5.

### Step 5. Measure and note (this is what Aaron will want)
Once the wiring has been checked and works, it's fine to connect the Mac instead of the power bank and use the Serial Monitor.

- **Current.** Hold a digit (type `5`). Meter on DC V across Rk. Current in mA = volts ÷ 6.6 (your two 3.3 kΩ). Aim for about 4 mA (26 V); never above 6 mA (40 V). If it's high, swap Rk for 8.0 kΩ (4.7 + 3.3) or 10 kΩ.
- **Every digit.** Type `0` to `9` in turn. Does each light cleanly, at the same brightness?
- **No starter raised.** Type `n`. Does the tube stay dark, or pick a digit at random? (This tells us whether the starters alone can blank a tube, or whether blanking needs the supply switched off, which is what Aaron mentioned.)
- **The sweep.** Type `s`. Does it look like the emulator's cold start?
- **Lower voltage.** Swap in the 16 V transformer (about 110 V peak) and repeat. Do all digits still strike every time, with no flicker?
- **Half-wave.** Optional: replace the bridge with a single 1N4007 (60 pulses a second instead of 120). Any visible flicker?

Write the readings in this table and send it to me.

| | 12 V transformer | 16 V transformer |
|---|---|---|
| Transformer AC V | | |
| Bridge DC V | | |
| Volts across Rk (digit 5) | | |
| Digits that won't light | | |
| `n`: dark or random? | | |
| Flicker? | | |

## Where we should match Aaron's design

| | Our bench | Aaron's module (from his 25 Nov answers) | What to do |
|---|---|---|---|
| Anode | At logic ground (Philips) | Not stated | Ask him; our firmware doesn't care, but the module interface does. |
| Starter drive | 0 V / 5 V via 330 kΩ | 5 V starter drive, about 5 mA peak per module | Same idea. Ask his starter resistor value. |
| Supply peak | ~140 V (12 V transformer), ~110 V (16 V) | 110 V peak | Step 5's "lower voltage" row tests his figure directly. Our open question to him was whether 110 V is peak or transformer voltage. |
| Pulses | 120 a second, full-wave | 70 Hz half-wave | Philips draws full-wave. One reader on the neonixie list found half-wave erratic and full-wave stable, and another quoted a minimum of about 80 pulses a second. Our half-wave row gives real evidence. Worth raising with him. |
| Rk, capacitor | 6.8 kΩ, 0.033 µF | Not stated | Ask. |
| Orientation | Pin 1 at top, 0 at top | Agreed 0 at top | Matches. |

## Sources

- Philips Z550M data sheet, 5 May 1961 (tentative data), from [lampes-et-tubes.info](https://lampes-et-tubes.info/cd/cd004.php?l=e). Saved here as two images.
- [The making of the Z550M/ZM1050](https://www.dos4ever.com/Z550M/Z550M.html), dos4ever (strike levels, history).
- [8453/Z550M erratic](https://groups.google.com/g/neonixie-l/c/uVu3BIr_9Uc), neonixie-l, 2021 (DC locks one digit on; half-wave vs full-wave; capacitor placement).
- [tube-tester.com Z550M page](https://www.tube-tester.com/sites/nixie/data/z550m/z550m.htm) (84 V, 3 mA typical).

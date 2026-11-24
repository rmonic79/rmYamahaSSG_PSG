# 00 — Sources: provenance and classification

Where every fact in this core comes from. In a clean-room project this is not
paperwork: it is the record that shows the RTL was written from admissible sources.
The other documents in `docs/` and the comments in `rtl/rmYM2149.sv` cite their
sources with the tags defined here.

The manufacturer documents are third-party copyrighted material and are not in this
repository.

## Documents

| Tag | Document | Class |
|---|---|---|
| **[DS]** | Yamaha, *YM2149 Software-Controlled Sound Generator (SSG)*, datasheet, 12 pages (1992 printing). The primary source: pins, bus control, register array, the frequency formulas, mixer, level control, envelope shapes, D/A converter law, electrical and AC characteristics | manufacturer documentation |
| **[GI]** | General Instrument, *AY-3-8910 / 8912 Programmable Sound Generator*, data manual. Used only as a cross-check of [DS] on the register map and the formulas, which agree; the core follows [DS] where the two differ in wording | manufacturer documentation |
| **[MEAS]** | Behaviour measured at the pins of an SSG reference core, used strictly as a black box (its source was never read): the exact clock enable on which each event happens, which no datasheet states. The measurements are listed in `01-behaviour.md`, each with the probe that fixed it | measurement, black box |

Page numbers are those printed on the datasheet.

### What was deliberately not used

- no source of any existing core or emulator, under any licence;
- no wiki, forum post or commercial book describing undocumented behaviour: the
  problem is not that someone reverse-engineered it, it is that the claim arrives
  without provenance and cannot be checked;
- no software written for the part, read as a behavioural reference.

### Tags used in the documents and in the RTL

| Tag | Meaning |
|---|---|
| `[DS p.N]` | read in the datasheet, page N |
| `[GI]` | read in the GI data manual |
| `[MEAS probe]` | measured at the pins of the reference, by the named probe of the private differential bench |
| `[CALC]` | computed from a stated source (formula, count of steps on a figure) |
| `[ASSUMED]` | an assumption, stated as such, with what would settle it |
| `[NO GREEN SOURCE]` | behaviour the core implements without a manufacturer source; taken from the reference and to be settled on a real chip |

## What the datasheet gives

### Pins and reset `[DS p.3-4]`

- `DA7~DA0`: bidirectional data/address bus. In address mode `DA3~DA0` is the register address and `DA7~DA4` must be 0.
- `A8` (pull-up) and `/A9` (pull-down): chip select, `/A9 A8 = 01` with `DA7~DA4 = 0000` `[DS p.4-5]`.
- `/RESET`: active low; "the contents of all registers in the array are reset to '0'". Pull-up.
- `CLOCK` and `/SEL`: the master clock is the input clock when `/SEL` is high and the input clock divided by 2 when `/SEL` is low; the formulas below are in terms of the master clock `[DS p.3, p.5]`.
- `BDIR, BC1, BC2`: bus control (read / write / address / inactive), with the redundant decoder of Table 1 and the reduced one of Table 2 `[DS p.3]`.
- `ANALOG CHANNEL A, B, C`: one D/A converter per channel `[DS p.4]`.
- `IOA7~IOA0`, `IOB7~IOB0`: two 8-bit I/O ports, pull-up `[DS p.4]`.
- `TEST1`: do not connect.

### Register array `[DS p.5, Table 3]`

| Reg | Function | Bits |
|---|---|---|
| R0 / R2 / R4 | tone period, fine, channels A / B / C | TP7..TP0 |
| R1 / R3 / R5 | tone period, rough | B3..B0 = TP11..TP8; B7..B4 not used |
| R6 | noise period | B4..B0 = NP4..NP0 |
| R7 | mixer and port direction | B7 = IOB, B6 = IOA (1 = output); B5..B3 = noise C, B, A; B2..B0 = tone C, B, A (0 = enabled) |
| R8 / R9 / RA | level, channels A / B / C | B4 = M (1 = level from the envelope); B3..B0 = L3..L0 |
| RB / RC | envelope period, fine / rough | EP7..EP0 / EP15..EP8 |
| RD | envelope shape | B3 = CONT, B2 = ATT, B1 = ALT, B0 = HOLD |
| RE / RF | I/O port A / B data | 8 bits |

### Formulas `[DS p.5-7]`

- tone: fT = fMaster / (16 · TP), TP the 12-bit value in decimal;
- noise: fN = fMaster / (16 · NP), NP 5 bits;
- envelope repetition: fE = fMaster / (256 · EP), EP 16 bits; the envelope generator counts its clock 32 times per
  pattern cycle, so the step clock is 32 · fE = fMaster / (8 · EP) `[CALC]`.

### Mixer `[DS p.6 §(3)]`

"Sound is output when a '0' is written to the register": a 0 bit enables tone or noise on its channel; with both set
to 1 nothing is output on that channel. Port direction: 0 = input.

### Level control `[DS p.7 §(4)]`

M = 0: the level is fixed, one of 16 selected by L3..L0. M = 1: the level is the 5-bit output E4..E0 of the envelope
generator and varies with it.

### Envelope shapes `[DS p.7 §(6), p.8 Table 4]`

32 steps per ramp (5-bit counter). The ten printed rows of Table 4 (the first two with ALT and HOLD as don't-care):

| CONT | ATT | ALT | HOLD | Shape |
|:--:|:--:|:--:|:--:|---|
| 0 | 0 | x | x | one falling ramp, then flat at minimum |
| 0 | 1 | x | x | one rising ramp, then a step down to minimum, flat |
| 1 | 0 | 0 | 0 | repeated falling sawtooth |
| 1 | 0 | 0 | 1 | one falling ramp, then flat at minimum |
| 1 | 0 | 1 | 0 | repeated triangle, falling first |
| 1 | 0 | 1 | 1 | one falling ramp, then a step up to maximum, flat |
| 1 | 1 | 0 | 0 | repeated rising sawtooth |
| 1 | 1 | 0 | 1 | one rising ramp, then flat at maximum |
| 1 | 1 | 1 | 0 | repeated triangle, rising first |
| 1 | 1 | 1 | 1 | one rising ramp, then a step down to minimum, flat |

### D/A converter `[DS p.8, Fig. 1]`

"Conversion from linear input to logarithmic output". Fig. 1 plots the 32 output levels; on the printed page the
labels are faint. Read on the native scan with the contrast raised and the figure enlarged twice `[CALC]`:

- the Y axis reads `1.0 .841 .707 .595 .5 .42 .354 .297 .25 .21 .177 .149 .125`: the law 2^(−k/4), a ratio of 0.8409
  per step, −1.505 dB, a halving every four steps;
- the fixed-level labels 15..9 on the left staircase sit on the odd envelope steps 31, 29, ..., 19: **a fixed level L
  selects step 2L + 1**; the labels 8..0 are illegible, and the law extended gives L = 0 → step 1
  `[NO GREEN SOURCE — L = 0: to be measured on a real chip]`;
- the envelope staircase on the right is labelled 31 at the top down to 0 on the baseline.

The core keeps the step itself exact (outputs `lvl_a/b/c`) and applies one shared table for the voltage, `round(1023 ·
2^(−(31−E)/4))` with E0 = 0, in 10 bits (from 10 bits up all 32 steps are distinct). **The table is provisional**: it is
the law printed on the sheet, not the voltage of a chip `[NO GREEN SOURCE — the 32 real voltages: to be measured]`.
Changing the values touches one function in the RTL.

### Electrical and AC characteristics `[DS p.9-11]`

Pull-ups on A8, /SEL, /RESET and the ports, pull-down on /A9 (so the idle defaults are A8 = 1, /SEL = 1, /RESET = 1,
/A9 = 0); the clock limits ("max. 2 MHz when /SEL is high"); set-up and hold of address and data; the bus timing
diagrams. None of it changes the digital behaviour the core implements, which is driven by one clock and one clock
enable.

## What the datasheet does not say

Checked on all twelve pages `[DS]`:

- the behaviour with TP = 0, NP = 0 or EP = 0 (the formulas divide by zero and there is no note);
- the structure of the noise generator: length, taps, polynomial, seed ("pseudo-random waveforms" is all it says);
- a numeric table of the D/A levels (only Fig. 1);
- what the audio output does after reset, beyond "all registers reset to 0";
- the internal phase and alignment of the dividers: on which master-clock cycle each counter advances;
- the read-back of RE / RF when the port is an input;
- the mixer waveform figures referred to in §(3) (the figure numbers on the sheet point elsewhere).

Everything in that list that the core needs was measured at the pins of the reference `[MEAS]` and is listed, with its
status, at the end of `01-behaviour.md`. None of it has a manufacturer source: those facts are the ones to settle on a
real chip.

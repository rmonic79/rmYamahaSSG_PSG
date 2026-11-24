# Status — version 1.0

## What is in this repository

- **The core**: `rmYM2149` (`rtl/rmYM2149.sv`), one module, standalone (`STANDALONE = 1`) or as the SSG section of a
  host chip (`STANDALONE = 0`, used by the YM2203, YM2610 and YM2608 of rmYamahaFM).
- **The bench** (`sim/`): self-contained, 27 checks, expectations from the datasheet and from the core's invariants.
- **Two Quartus projects** (`quartus/`): the core alone, with and without the save state connected.
- **The DC removal filter** `rmYM2149_dcrm` (`rtl/rmYM2149_dcrm.sv`): a companion module for the mixer of a host, not a
  part of the chip; its bench (`sim/tb_dcrm.cpp`, `sim/dcrm_top.sv`) and its measurement project (`quartus/rmdcrm6`).
- **Documentation** (`docs/`): sources, the measured cycle-level model, the save-state map, the DC removal filter.

## On hardware

In use on real hardware (DE10-Nano) inside the YM2203 of the author's arcade cores; save and restore work.

## Verification of this tree

Run on the contents of this commit, from `sim/` (`make test`):

| group | checks | result |
|---|---|---|
| D1 tone frequency, TP = 1 / 2 / 16 / 255 / 4095 / 0 | 6 | PASS |
| D2 noise frequency NP = 1 / 3 / 31, sequence length 2^17 − 1 | 4 | PASS |
| D3 envelope frequency EP = 1 / 2 / 10, the 16 values of the shape register (the ten rows of Table 4) | 4 | PASS |
| D4 D/A steps and voltage law, envelope mode, mute, sum | 4 | PASS |
| D5 register widths, I/O ports, reset | 3 | PASS |
| D6 /SEL low: tone and sample rate | 2 | PASS |
| S1 save state: restore identical over 20,000 enables, negative control, no side effect of reading | 3 | PASS |
| I1 determinism | 1 | PASS |
| **total** | **27** | **27 PASS, 0 FAIL** |

Lint (`make lint`, Verilator 5.048, `-Wall`): clean.

### Privately, against the reference

The same RTL, compared every clock enable with an external SSG core used as a black box (private differential bench,
not redistributable): gap zero on 36 scenarios (tone periods at both extremes, noise, mixer, the 16 values of the
envelope shape register and the envelope period, the /SEL modes, reset, about two hundred cases of the envelope restart
under bus writes), plus the datasheet-level probe of the D/A steps; inside the YM2203 and the YM2610, gap zero on the
ports and on the register read-back, matching the reference in all prescaler modes from reset (see the open point on
the clock division below). Last full run 2026-11-10.

### The DC removal filter

`make test_dcrm`: the RTL beside the C formula, sample by sample, in two configurations (the default one and `XW` 12,
`FRAC` 9, `TAU` 7) over 1,075,031 strobes: 0 differences in both, the output never changes between strobes; the three
controls hold (exact return to 0 from 0 and from 255 to every level of the D/A; the C code as written equal to the
parametric formula; a formula with `TAU - 1` seen as different). Details in `docs/03-dc-removal.md`.

## Size and speed

Quartus 17.0, Cyclone V `5CSEBA6U23I7`, 96 MHz, entity `rmYM2149`, ports registered at the pins, 2026-11-10:

| project | ALMs | registers | M10K | DSP | setup slack 100 °C / −40 °C |
|---|---|---|---|---|---|
| `quartus/rm49noss` (save state unconnected) | 197.2 | 379 | 0 | 0 | +1.687 / +1.522 ns |
| `quartus/rm49test` (save state connected) | 468.0 | — | 0 | 0 | +1.415 / +1.405 ns |
| inside the YM2203 (rmYamahaFM) | 207.9 / 476.9 (builds of 2026-11-10); 480.6 with the save state in the build of 2026-11-25, 474.1 inside the YM2610 | — | 0 | 0 | — |

The DC removal filter, `quartus/rmdcrm6` (six instances as a host uses them): 132.1 ALMs, 186 registers, no M10K, no
DSP; per instance about 22 ALMs and 31 registers; setup slack +4.621 / +4.224 ns at 100 °C / −40 °C, hold +0.408 / +0.430 ns.

## Open points

- **The 32 D/A voltages are the datasheet's law, not a measurement.** The step is exact; the voltage table
  (`a/b/c`) is provisional and will be replaced with values measured on a real chip. Changing it touches one function.
- **Fixed level L = 0.** Fig. 1 of the datasheet is legible for L = 15..9 (odd steps, 2L + 1); the law extended gives
  step 1 for L = 0; to be confirmed on a real chip.
- **Facts without a manufacturer source** (`docs/01-behaviour.md` §9): the noise register's polynomial and seed, the
  behaviour at period 0, the end-of-cycle rules of the envelope and the handling of restarts under bus writes, the
  state after reset, the read-back of an input port. All as measured on the reference; all to be settled on a real
  chip.
- **The clock division inside the YM2203 follows the reference, and the manufacturer's OPNA manual says otherwise.**
  Inside the YM2203 the SSG runs one octave above the formulas the OPNA manual prints for the SSG section at the default
  prescaler (fT = φM / 64 TP); the core matches the reference there (unit U = 4 at φM / 4) and the manual inside the
  YM2610 (U = 8 at φM / 4). No manufacturer source settles the YM2203 itself; `docs/01-behaviour.md` §8. The decision
  belongs to rmYamahaFM, where the host lives.
- **Not covered**: U = 16 inside a host chip (the YM2203 at its /2 prescaler); the host's divider phase right after a
  prescaler change (an open point of rmYamahaFM).

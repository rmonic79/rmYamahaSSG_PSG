# rmYamahaSSG_PSG — the Yamaha SSG / AY-3-8910 sound generator in SystemVerilog

![version](https://img.shields.io/badge/version-1.0-blue) [![license](https://img.shields.io/badge/license-GPL--3.0--or--later-green)](LICENSE)

A from-scratch FPGA implementation of the Yamaha YM2149 SSG and the AY-3-8910 family
of programmable sound generators, written from the manufacturers' datasheets and from
behaviour measured at the pins, and verified sample by sample.

The same core serves twice: as a standalone chip, and as the SSG section inside
[rmYamahaFM](https://github.com/rmonic79/rmYamahaFM), where it is instantiated by the
YM2203, the YM2610 and the YM2608. Those are not several implementations kept in step
by hand — they are one module with a different clock division and a different bus
attachment.

---

## Table of contents

- [Status](#status) · [Size and speed](#size-and-speed) · [How it is built](#how-it-is-built)
- [How this was written](#how-this-was-written) · [Verification](#verification) · [Reproducing the tests](#reproducing-the-tests)
- [Using the core](#using-the-core) · [Repository layout](#repository-layout)
- [What is not here](#what-is-not-here) · [Documentation](#documentation) · [License](#license)

---

## Status

Working, in use, and verified both ways round: standalone, and in place inside the
YM2203, where it has run commercial arcade programs on hardware (DE10-Nano) in the
author's arcade cores.

What is implemented: three tone channels with 12-bit periods, the noise generator, the
mixer, per-channel level with envelope selection, the envelope generator with the 16
values of its shape register (the ten rows of Table 4 of the datasheet), the two I/O ports, the /SEL clock divider, and the register file with its
read-back behaviour.

Save states are inside the chip and reachable through its own ports. A save taken
mid-stream and restored into a fresh instance reproduces the following samples bit for
bit — checked with a negative control, where one word is deliberately left out of the
restore to confirm the test would have noticed.

**Output levels come from the datasheet.** Each channel's level is the exact 5-bit step
of the 32-step D/A converter, available on its own port (`lvl_a/b/c`, 0 when the mixer
is low): a fixed volume L selects step 2L+1 — read off Fig. 1 of the Yamaha datasheet,
where the fixed-level labels 15..9 sit on the odd steps — and the envelope selects its
own step. The voltage outputs (`a/b/c`, 10 bits, all 32 steps distinct) apply one
shared table that follows the datasheet's law, 2^(−k/4) per step (−1.5 dB); that table
is declared **provisional** and will be replaced by voltages measured on a real chip.

## The DC removal filter

`rtl/rmYM2149_dcrm.sv` is a small companion module, not a part of the chip: the levels of the SSG are
unsigned, so a channel that plays carries half of its level as a constant offset, and a host that mixes
the SSG with signed sources removes that offset first. The module is a first-order high-pass (an
exponential average subtracted from the input), one instance per channel, clocked by the host's sample
strobe; with its defaults the time constant is 1024 samples, and after any change of a constant input the
output returns to exactly 0. It costs about 22 ALMs per instance, no block memory and no DSP. The exact
arithmetic, the same formula in C for software ports, the bench and the measured cost are in
`docs/03-dc-removal.md`.

## Size and speed

Measured with Quartus 17.0 for a Cyclone V `5CSEBA6U23I7` at **96 MHz**, entity
`rmYM2149`, every port registered at the pins (the projects are in `quartus/`).

| | standalone, no save state | standalone, with save state | inside the YM2203 |
|---|---|---|---|
| logic cells (ALMs) | **197** | 468 | 208 / 477 (YM2203 builds of 2026-11-10; the build of 2026-11-25 reads 481 with the save state) |
| registers | 379 | — | — |
| block memories (M10K) | **0** | **0** | **0** |
| DSP blocks | **0** | **0** | **0** |
| setup slack at 96 MHz, worst corner | **+1.52 ns** | **+1.41 ns** | — |

No block memory is used, and that does not depend on a project setting: the tables are
plain logic (case statements, nothing shaped like a memory), so there is nothing for the
synthesiser to put into a block RAM. Checked by building `quartus/rm49noss` with the
shift-register inference left at its default: identical result, 197.2 ALMs, 379
registers, 0 M10K. The only synthesis attribute in the source is the area optimisation
technique (`OPTIMIZATION_TECHNIQUE AREA` on the module); the projects also set
`AUTO_SHIFT_REGISTER_RECOGNITION OFF` in their `.qsf`, which, as that build shows,
changes nothing here. In the designs this core goes into, block memories are the scarce
resource and logic is not. Save states cost 271 cells; they can be left unconnected, in
which case the synthesiser removes them.

## How it is built

One module, two configurations, selected by how it is wired rather than by duplicating
code.

**Standalone**, the chip as sold: its own /SEL divider, its own bus, its own I/O ports.

**Inside the OPN**, where the SSG shares the host chip's clock domain and bus timing.
That brought out a behaviour the datasheet does not describe and which measurement had
to settle: a write is held and re-applied on every clock enable to the addressed
register — including while the address itself is still live on the bus — until a
specific point in the host's own cycle. Implemented from the measurement, with the
ports inert when the core is standalone, so one module covers both without a fork.

## How this was written

Two classes of source, and nothing else:

1. **Manufacturer documentation** — the Yamaha YM2149 datasheet and the General
   Instrument AY-3-8910 data manual. This part of the project was the fortunate one:
   unlike the FM sections, the SSG is well documented by its makers.
2. **Behaviour measured at the pins** of a reference used strictly as a black box, for
   the places where the datasheets are silent — chiefly the exact clock on which things
   happen, which no datasheet states and which a differential bench measures directly.

Deliberately **not** used: no source of any existing core or emulator, under any
licence; no wiki or forum post describing undocumented behaviour, because the problem
is not that someone reverse-engineered it — it is that the claim arrives without
provenance and cannot be checked.

The reference core lives **outside this repository** and its source was never read.
Every claim in `docs/` is marked with where it came from: read from a datasheet with its
page, measured at the pins with its probe, computed with its formula, or assumed — and
then it says so. The facts the core implements without any manufacturer source are
listed in one table (`docs/01-behaviour.md`, §9): they are the ones to settle by
measuring a real chip.

## Verification

**In this repository** — `sim/`, one self-contained bench, 27 checks, every expectation
printed in the datasheet or an invariant of the core: the tone, noise and envelope
frequency formulas measured on the outputs; the 16 values of the envelope shape
register read step by step against the ten rows of Table 4; the D/A steps and the voltage law; register widths, port direction and
read-back, reset; the /SEL divider; the save state, with its negative control;
determinism.

**Against the reference, privately** — the core and an external SSG core, used as a
black box, run side by side in one testbench — same clock, same reset, same register
writes — and the harness compares the outputs **every clock enable**. Gap zero across
36 scenarios covering tone periods at both extremes, noise, the mixer, the 16 values of
the envelope shape register and the envelope period, the /SEL modes, reset, and some two
hundred cases of the envelope restart under bus writes; the same inside the YM2203 and
the YM2610, matching the reference in all prescaler modes from reset — with one open
point on the clock division inside the host chips, stated in `STATUS.md`. Those benches need third-party
code that cannot be redistributed, so they are not part of this repository; the probes
are named in `docs/01-behaviour.md` next to the rules they fixed.

**On hardware** — inside the YM2203 of the author's arcade cores, on a DE10-Nano.

## Reproducing the tests

```
cd sim && make test
```

Verilator 5.x and a C++17 compiler; nothing else. `sim/README.md` lists every check. `make test` runs
the bench of the chip and the bench of the DC removal filter (`make test_dcrm` for the filter alone).

## Using the core

```systemverilog
rmYM2149 #(.STANDALONE(1)) u_ssg (
    .clk, .clk_en, .rst_n,                   // one clock, one clock enable per SSG step; reset active low
    .sel,                                    // /SEL pin: 1 = master clock = clk_en rate, 0 = divided by 2
    .addr, .cs_n, .wr_n, .din, .dout,        // register interface (4-bit address, combinational read-back)
    .sound,                                  // a + b + c, 12 bits
    .a, .b, .c,                              // per-channel voltage, 10 bits (provisional datasheet table)
    .lvl_a, .lvl_b, .lvl_c,                  // per-channel D/A step, exact: 0..31, 0 when the mixer is low
    .sample,                                 // one pulse per sample (every 8 enables, 16 with /SEL low)
    .ioa_in, .ioa_out, .ioa_oe,              // the two I/O ports
    .iob_in, .iob_out, .iob_oe,
    .ss_addr, .ss_wdata, .ss_we, .ss_rdata   // save state, words 0..14 (docs/02-save-state.md)
    // bus_en, reg_en, unit and the pend_* ports are for the OPN host; tie them to 0 when standalone (unit = 1)
);
```

The core takes a clock and a clock enable; it does not divide its own clock, so that
it costs the same as the part it replaces when measured at the same boundary. One
enable is one step of the chip's dividers: with the chip's nominal clock, one enable
per master-clock cycle. Inside the OPN chips the same module is instantiated with the
host's division and with the write-pending ports connected; standalone, those ports are
inert.

## Repository layout

```
rtl/        the core, one module, and the DC removal filter for a host's mixer (rmYM2149_dcrm)
docs/       sources, the measured model, the save-state map, the DC removal filter
sim/        the self-contained benches (the chip; the filter)
quartus/    the measurement projects (the chip with and without save state; six filters as a host uses them)
STATUS.md   what is in this tree, what was run on it, what is open
```

## What is not here

- **No system.** This is a sound generator, not a machine.
- **The reference core and the comparison benches.** They live outside the repository;
  the reference is used as a black box and its source was never read.
- **The manufacturer datasheets.** Third-party material; `docs/00-sources.md` says what
  they are and what was taken from each page.

## Documentation

- `docs/00-sources.md` — provenance: the datasheets, what each gives, what none gives.
- `docs/01-behaviour.md` — the cycle-level model the RTL is written from, every rule
  with its source, including the host-chip variants and the facts without a
  manufacturer source.
- `docs/02-save-state.md` — the fifteen words.
- `docs/03-dc-removal.md` — the DC removal filter: arithmetic, the same code in C, verification, cost.

## License

rmYamahaSSG_PSG is Copyright (c) 2026 Umberto Parisi (rmonic79). It is released under the
**GNU General Public License, version 3 or (at your option) any later version**: the
full text is in [LICENSE](LICENSE), and every source file carries the same notice.

For use without the obligations of the GPL — for example in a closed-source product —
a **commercial license** is available from the author, who can also be contacted for
other licensing needs: rmonic79 on GitHub.

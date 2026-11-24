# sim/ — the self-contained bench

One bench, one command. It builds the RTL with Verilator, runs 27 checks, prints a verdict per check and exits
non-zero on failure. Nothing needs setting up: no ROMs, no external cores, no configuration.

## Requirements

Verilator 5.x and a C++17 toolchain. On Windows under MSYS2 use the MinGW64 environment (`make` and Verilator both
live there).

## Running it

```sh
cd sim
make test       # build obj_test/VrmYM2149 and obj_dcrm/Vdcrm_top and run them
make test_dcrm  # the bench of the DC removal filter alone
make lint       # Verilator --lint-only of the RTL (the chip and the filter)
make clean
```

It prints one line per check and a summary:

```
D1   PASS : tone TP =    1: half period 8..8 enables (datasheet fT = fM / 16 TP: 8 TP = 8)
...
S1   PASS : save state: 15 words read at enable 7777 and loaded into a fresh instance: the following 20000 enables are identical on every output
S1   PASS : negative control: word 7 (the noise state) left out of the restore: the outputs differ (first at enable 110)
I1   PASS : two identical runs: fingerprint ce675fbfdc6e8e38 = ce675fbfdc6e8e38

27 PASS, 0 FAIL
```

## What it checks, and against what

Every expectation is either printed in the manufacturer's datasheet (`docs/00-sources.md`) or an invariant of the core
itself. Nothing here compares the core with another implementation.

| Group | Checks | Expectation and its source |
|---|---|---|
| **D1** tone | TP = 1, 2, 16, 255, 4095; TP = 0 | half period of the tone output = 8 · TP enables, i.e. fT = fM / (16 TP) `[DS p.5]`; TP = 0 silent (the core's declared choice, `docs/01 §9`) |
| **D2** noise | NP = 1, 3, 31; the sequence | the output changes only at multiples of 16 · NP enables, i.e. fN = fM / (16 NP) `[DS p.6]`; the bit sequence repeats after exactly 2^17 − 1 shifts with 2^16 − 1 ones: the complement of a maximal-length 17-bit register (`docs/01 §4, §9`) |
| **D3** envelope | EP = 1, 2, 10; all 16 values of RD | a repeating sawtooth restarts every 256 · EP enables, i.e. fE = fM / (256 EP) `[DS p.7]`; the 16 values of the shape register produce the ten rows of Table 4 `[DS p.8]`, read step by step over four ramps of 32 steps |
| **D4** levels | fixed L = 0..15; envelope mode; mute; sum | step 2L + 1 and the voltage of the datasheet's law 2^(−k/4) `[DS p.7-8]`; step = envelope level in envelope mode; step 0 when the mixer mutes the channel `[DS p.6]`; sound = a + b + c |
| **D5** registers | masks; ports; reset | read-back widths 8/4/8/4/8/4/5/8/5/5/5/8/8/4/8/8 `[DS p.5]`; an input port reads the pin, an output port reads and drives the register `[DS p.6, docs/01 §1]`; all registers 0 after reset `[DS p.3]` |
| **D6** /SEL | TP = 16 with /SEL low; the sample pulse | every rate halves `[DS p.3, p.5]`: half period 16 · TP, one sample every 16 enables instead of 8 |
| **S1** save state | save at enable 7777, restore, 20,000 enables; negative control; side effects | the restored instance is identical on every output on every enable; leaving word 7 out makes it differ; reading the words changes nothing |
| **I1** determinism | two runs | identical fingerprints |

The checks on the cycle on which things happen — which enable latches a period, when a restart is taken, the phases of
the output stage — are in the private comparison bench, which runs this core against an external SSG core used as a
black box; that bench needs third-party code that cannot be redistributed and is not here. Its results are summarised
in `STATUS.md`.

## Files

```
tb_rmYM2149.cpp   the bench
Makefile          build and run
```

## The bench of the DC removal filter

`tb_dcrm.cpp` with the top `dcrm_top.sv` runs `rmYM2149_dcrm` beside the C formula of `docs/03-dc-removal.md`, sample by
sample, in two configurations of the parameters: silence, steps between every level of the D/A and back, the extremes of
the signed range, uniform random input, square waves of random levels and periods, strobes at irregular intervals,
resets in the middle. It checks that the output is equal to the formula after every strobe and never changes between
strobes. Three controls run first: the output returns to exactly 0 from 0 and from 255 to every level; the C code as
written agrees with the parametric formula; a formula with another time constant is seen as different.

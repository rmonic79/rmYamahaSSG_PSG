# 03 — DC removal of the channel outputs (`rtl/rmYM2149_dcrm.sv`)

The levels of the SSG are unsigned: a channel that plays a square wave between 0 and a level carries
half of that level as a constant offset. A host that mixes the SSG with signed sources (FM, ADPCM)
removes that offset first. `rmYM2149_dcrm` does it, one instance per channel, at the host's sample
rate. It is not part of the chip: the real part has no such filter, its output stage is analogue.

## 1. The filter

At every sample strobe, all arithmetic in two's complement, every right shift arithmetic (a floor):

```
m <= m + (((x << FRAC) - m + 2^(TAU-1)) >>> TAU)       mean of x, FRAC fractional bits, rounded step
y <= sat(x - ((m + 2^(FRAC-1)) >>> FRAC))              with the new m, rounded; sat = the signed range of XW bits
```

A first-order high-pass: the mean follows the input with a time constant of 2^TAU strobes and is
subtracted from it. With the defaults (`XW` 9, `FRAC` 11, `TAU` 10) the time constant is 1024 strobes,
5.3 ms at a 192 kHz strobe (a corner near 30 Hz), and the output range is −256..255. The mean starts at
zero after reset; `y` is registered, zero until the first strobe, and changes one clock after each strobe.

**Why 11 fractional bits.** The rounded step stops when the mean is within 2^(TAU−1) = 512 of its target
`x << FRAC`, from either side. The rounded output is exact when that error is below half an output step,
2^(FRAC−1). So the output returns to exactly 0 after any change of a constant input if 512 < 2^(FRAC−1),
that is `FRAC` ≥ 11 (`FRAC > TAU` in general). With 10 bits a mean resting 512 above its target would leave
an output of 1.

**No adder for the roundings.** The register holds `m + 2^(FRAC−1)`. Then the rounding of the output is a
bit selection, and the two rounding constants of the step, 2^(FRAC−1) + 2^(TAU−1) < 2^FRAC, fill the low
bits of `x << FRAC`, which are zero.

| Port / parameter | Meaning |
|---|---|
| `XW` | width of `x` and `y`, signed (default 9) |
| `FRAC` | fractional bits of the mean (default 11; must be greater than `TAU`) |
| `TAU` | time constant, 2^TAU strobes (default 10) |
| `clk`, `rst` | clock; synchronous reset, active high |
| `sample` | sample strobe, one clock |
| `x` | channel level, sampled at the strobe; a channel output of the SSG enters as `{1'b0, level}` |
| `y` | the level without its mean |

## 2. The same filter in software

The author's software ports of the same machines use this code, 32-bit integers and
arithmetic shifts, which gives the same samples as the RTL:

```
m += ((x << 11) - m + 512) >> 10;        // m = 0 after reset
y  = x - ((m + 1024) >> 11);
y  = y < -256 ? -256 : y > 255 ? 255 : y;
```

The filter is a choice of the author, not a measurement: no source describes a DC filter in the chip,
because there is none. Its time constant and its exact return to zero match the filter the author's cores
used before this one; against that filter, run as a black box on the same input, the outputs differ by at
most one step.

## 3. Verification

`sim/tb_dcrm.cpp` (Verilator, no external code) runs the RTL beside the C code, sample by sample, in two
configurations — the default one and `XW` 12, `FRAC` 9, `TAU` 7 — over 1,075,031 strobes: silence, steps
between every level of the D/A and back, the extremes of the signed range held and alternating, uniform
random input, square waves of random levels and periods, strobes at irregular intervals with the input
changing between them, resets in the middle. Result: **0 differences in both configurations**, and the
output never changes between strobes. Three controls run first and must hold: from 0 and from 255 to every
level of the D/A the output ends at exactly 0; the C code above, as written, agrees with the parametric
formula on every input; a formula with `TAU − 1` disagrees with it (886,277 differences), so the comparison
does see a difference.

## 4. Cost
Measured with Quartus 17.0 on a Cyclone V `5CSEBA6U23I7` at 96 MHz, six instances as a host uses them
(`quartus/rmdcrm6`: input `{1'b0, level}`, one strobe, every port registered at the pins). Per instance:
21.9 to 22.2 ALMs, 48 to 49 ALUTs, 30 to 32 registers, no block memory, no DSP; six instances 132.1 ALMs,
289 ALUTs, 186 registers. Worst setup path inside the filter (from the mean to the output): 5.631 ns, slack
+4.621 ns at 100 °C; 6.047 ns, +4.224 ns at −40 °C; three logic levels. Hold slack +0.408 / +0.430 ns.

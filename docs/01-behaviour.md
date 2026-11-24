# 01 — Behaviour: the measured model the RTL is written from

The datasheet gives the registers and the frequency formulas (`00-sources.md`). It does not say on which clock cycle
anything happens. This document is the cycle-level model of the chip as the core implements it: every rule is marked
with its source — `[DS]` for the datasheet, `[MEAS probe]` for a measurement at the pins of a reference used as a
black box, by the named probe of the private differential bench. The RTL (`rtl/rmYM2149.sv`) was written **from** this
model; the comments in the RTL repeat the same tags.

## Conventions

- `cen` = one SSG clock enable (`clk_en`). The core has one clock and advances only on `cen`.
- `n` = number of enables since the release of reset (the first enable after the release is n = 0).
- The **unit** U is the number of enables per tone/noise tick frame: U = 8 standalone with `sel = 1`, U = 16 with
  `sel = 0`, U = 4 inside the YM2203 (where the host feeds one enable every four of its own). The phases below are
  given for U = 8; §7 and §8 give the other two.

## 1. Bus, registers, read-back

- A write is `~cs_n & ~wr_n` sampled at a `cen`; the register is updated in that `cen`. Masks: R1/R3/R5 4 bits, R6
  5 bits, R8–RA 5 bits, RD 4 bits, RE/RF 8 bits `[DS p.5]` `[MEAS dout, r13f]`.
- Read-back is combinational. RE and RF return the pin when the port is an input (R7 bit 6/7 = 0), the register when
  it is an output. Output ports and direction bits change **in the same `cen`** as the write (see-through)
  `[MEAS dout]`.
- Reset: all registers 0 `[DS p.3]`; the whole internal state cleared, except the restart request of §5 `[MEAS rst2,
  rst3]`.

## 2. Output stage (U = 8 and U = 16 alike)

- The level of a channel (fixed amplitude or envelope) is taken from the register at n = 0 / 1 / 2 mod 4 (A / B / C);
  a write of R8–RA on that same edge is **not** seen. The channel output (the level passed to the mixer) is loaded on
  the edge after (n = 1 / 2 / 3 mod 4) `[MEAS dac, sel0, iso_dac]`.
- The mixer enables of a channel (tone, noise: R7) are taken **two enables before** the load of that channel's output
  (A at n = 3, B at n = 0, C at n = 1 mod 4), without seeing a write on the same edge; identical with sel = 0
  `[MEAS mix: 32 phases × 3 channels × 2 sel]`.
- `sound = a + b + c` is registered at n = 0 mod 4. The `sample` pulse is at n = 0 mod 8 (sel = 1), n = 0 mod 16
  (sel = 0), and follows `sel` immediately `[MEAS align, sel0]`.
- The level is the step of the 32-step D/A converter `[DS p.7, p.8]`: fixed amplitude L (bit 4 = 0) → step 2L + 1;
  envelope mode (bit 4 = 1) → step = the 5-bit envelope level; channel muted by the mixer → step 0. The step is exact
  on `lvl_a/b/c`; the voltage on `a/b/c` comes from the provisional table of `00-sources.md`. Mixer:
  `(tone | tone_disabled) & (noise | noise_disabled)` `[DS p.6]`.

## 3. Tone (per channel)

- Tick at n = 4 / 5 / 6 mod 8 (A / B / C). 12-bit up-counter `c`: at the tick `c' = c + 1`; if `c' >= TP_l` then
  `c <= 0` and the output flip-flop toggles if `TP_l != 0`, is cleared if `TP_l = 0` (period 0 = silent, flip-flop at
  0). Half period = 8 · TP enables, i.e. fT = fMaster / (16 · TP) `[DS p.5]` `[MEAS tone: TP 1, 2, 3, 4, 16, 100,
  1000, 4095, 0; iso_tone]`.
- `TP_l` is the period **taken at the sample edge** (n = 0 mod 8; n = 0 mod 16 with sel = 0) from the register,
  a write on that same edge included; the next tick uses the new value. After TP = 0 the flip-flop is 0: the first
  match with the new period raises it to 1 `[MEAS sel0, noise "tone + noise", iso_tone 4926/5227, fuzz replay_toneB]`.

## 4. Noise

- The same kind of counter as the tone (tick at n = 4 mod 8, 5 bits) with period `NP_l`; on every match the
  flip-flop toggles if `NP_l != 0`, is cleared if `NP_l = 0`. On the rising edge of the flip-flop the shift register
  shifts; **the noise bit is registered at the tick AFTER the shift** (value 1 at reset). Hence one shift every
  2 · NP ticks = 16 · NP enables, i.e. fN = fMaster / (16 · NP) `[DS p.6]`; with NP = 0 the noise is frozen
  `[MEAS noise NP = 0]`.
- 17-bit LFSR, polynomial x^17 + x^14 + 1 (`{lfsr[15:0], lfsr[16] ^ lfsr[13]}`), reset state `17'h10000`, output = the
  **complement** of the oldest bit `lfsr[16]`. Fitted linearly over GF(2) on 2000 bits of the reference's noise stream
  and checked on 18,732 bits `[MEAS noise_fresh]` `[NO GREEN SOURCE]`.
- `NP_l` is two-staged: taken from the register at the sample edge (n = 0 mod 8, a write on that edge seen), handed to
  the counter at the following tick (n = 4), in use from the tick after that `[MEAS iso_noise 3023, iso_mix 2028,
  noise_fresh, fuzz 366]`.
- With NP = 0 the counter stays at 0 and the flip-flop at 0 (it does not toggle) `[MEAS fuzz 2863/2879/4256]`.

## 5. Envelope

- Fine tick at n = 1 mod 4. 16-bit counter `ec` with period `EP_l`: at the tick `ec' = ec + 1`; if `ec' >= EP_l` then
  `ec <= 0` and the flip-flop `eff` toggles if `EP_l != 0`, is cleared if `EP_l = 0`. **The envelope step happens at
  the fine tick AFTER the rising edge of the flip-flop** (so every 2 · EP ticks = 8 · EP enables, i.e. 32 steps per
  256 · EP enables = fE of the datasheet `[DS p.7]`); with `EP_l = 0` one step at every tick (4 enables). Neither the
  restart nor a write of RB/RC touches the counter `[MEAS epstart: EP = 1..4 written at n = 2/5/8, EP 1→2 and 1→3 at
  8 phases; iso_env; env]`.
- `EP_l` is taken at the fine tick from the register (it does **not** see a write on the same edge) and is in use from
  the tick after `[MEAS epstart "EP 1→2 at n = 64..71"]`.
- **Restart** (a write of RD): the **request** is posted if the previous `cen` had no bus write (a read does not count;
  a write of RD in the previous `cen` does not block it, since the request is already posted); it is **taken** at the
  next fine tick together with the shape (register value before the edge) and **applied** at the fine tick after that:
  `estep <= 0`, hold and inversion cleared. Between the tick that takes it and the application the request is cleared
  **only in a `cen` with no bus write**; if the writes go on until the next tick it is taken again (a second
  application with the shape then in the register). The restart has priority over the step in its tick `[MEAS r13,
  r13b..h, r13s0: about 200 cases, sel 1 and 0]`.
- **Shape**: the **base direction** of the ramp is the ATT taken with the restart; at the end of the cycle (`estep =
  31`) CONT / ALT / HOLD are read from the register **live** (even if the restart that wrote the register was lost):
  CONT = 0 → hold, with inversion if the live ATT = 1; HOLD = 1 → hold, with inversion if ALT; otherwise `estep <= 0`
  with inversion if ALT. In hold the counter stays at 31 and the level is `up ? estep : ~estep` with
  `up = ATT_base ^ inversion`. This reproduces the 16 values of the shape register, that is the ten rows of Table 4
  `[DS p.8]` `[MEAS shape: 16 register values]`.
- Reset with a pending request: reset takes the request not yet latched as a tick would (applied at the first tick
  after the release, with the shape cleared); a request already latched at the moment of reset is dropped `[MEAS rst6,
  fuzz_long 753755 and 1210136]`.

## 6. `sel = 0` (U = 16)

- The output stage (levels, mixer, sound) keeps the phases of sel = 1. The tone/noise ticks run in one 8-enable frame
  out of two (n = 4 / 5 / 6 mod 16), the fine tick in one 4-enable frame out of two (n = 1 mod 8), the sample at
  n = 0 mod 16. **The enable of a frame is decided at its start** (n = 0 mod 8 for tone/noise, n = 0 mod 4 for the
  envelope) with the value of `sel` at that moment and holds for the whole frame; the sample follows `sel` immediately
  `[MEAS sel0, fuzz 12620/23185/77773, replay_toneB 12626]`.
- The tone period is latched at the sample edge (n = 0 mod 16 with sel = 0) `[MEAS fuzz 46938]`.
- The rule "restart request lost if the previous `cen` had a write" is the same (one `cen`, not an internal cycle of
  two) `[MEAS r13s0]`.

## 7. Inside the OPN chips (`STANDALONE = 0`)

Measured on the YM2203 and YM2610 references, where the SSG section does not have the phases of the chip on its own:

- **Level and mixer are taken one enable earlier** than standalone (`ll_a = ld_d`, `mix_a` at `ld_c`, ...), in the
  YM2203 (U = 4) and in the YM2610 (U = 8): a volume or mixer write enters the output slot only if it precedes the
  update of `sound` by at least 5 enables, not 4 `[MEAS ssgx; x4/x6]`. The rule is "inside the chip", not "U = 4".
- **YM2610 = unit U = 8 with one enable every 4 bus `cen`** `[MEAS x3-x5]`: a tone of period 1 gives one edge every 32
  bus `cen`, `sound` is updated every 16, a period write is in time if it precedes the channel's tick by at least 16
  bus `cen`.
- **YM2203 = unit U = 4** with one enable every 4 bus `cen` at the /6 prescaler (every 2 at /3, every one at /2): tone
  tick every 4 enables, fine tick every 2 (on the even enables `[MEAS ssgx]`), output stage with the phases of U = 8.
  The period is taken **at** the channel's tick, after the compare, so a TP 0 → 1 write raises the tone at the second
  tick, not the first `[MEAS ssgtpw, ssgw]`; the periods of B and C are snapshotted at A's tick and taken by each
  channel at its own tick `[MEAS ssgtpw2]`. The envelope restarts at the first tick after reset `[MEAS ssgenv0]`.
- **Envelope in the YM2610**: the level takes the envelope index of the **previous** fine tick (`eidx_q`: steps and
  jumps come out 16 bus `cen` later than standalone, same values, same cadence) `[MEAS x7 with EP 4/$0A, 1/$0D,
  3/$08]`; the restart request is taken **at the enable before the fine tick** (`tk_acq`, k = 0 mod 4) and applied at
  the tick: the jump comes out 48 bus `cen` after the last useful `cen` of the write `[MEAS x8, 32 phases]`. In the
  YM2203 (U = 4) taking and index stay those of the fine tick.
- **Pending write** (the host's bus and the SSG clock are not the same): a data write is applied at the bus `cen` to
  the addressed register and then **re-applied on every enable to the register addressed at that moment** — an
  address written in the same `cen` counts — until the start of the host's FM tick (`pend_clr`), in all three
  prescaler modes; the window does not close in a `cen` that carries a bus write, and data written outside the SSG
  page while the window is open becomes the pending data; the pending data is already seen by the amplitudes, the
  envelope period, the shape and the mixer; a write of RD with the window open does not post a restart request, and a
  request taken is consumed at the application tick, repeating at the next tick only if the window of that RD write is
  still open `[MEAS io2/io3/io4, r13x, r13e, r13y, ssgx]`. The end-of-cycle bits of the shape are those of the
  register at the previous fine tick `[MEAS r13e, r13y]`.
- `[ASSUMED]` the YM2608, with its programmable prescaler, follows the rules of the YM2203.

## 8. What is not covered

- **The clock division inside the host chips is the reference's, not the manual's.** Inside the YM2203 the SSG runs
  in unit U = 4 with one enable every four bus `cen` (one tone edge every 16 bus `cen` at period 1, measured on the
  reference); the manufacturer's OPNA manual gives for the SSG section fT = φM / (64 TP), fN = φM / (64 NP),
  fE = φM / (1024 EP) at the default prescaler, which is one octave lower (it corresponds to U = 8 at φM / 4, the unit
  the core uses inside the YM2610). Which one a real YM2203 does is not settled by a manufacturer source for the 2203
  itself; the choice is documented as open in rmYamahaFM and in `STATUS.md`.
- U = 16 inside a host chip (the YM2203 at its /2 prescaler): phases not measured.
- The analog D/A: the core applies the law of the datasheet (`00-sources.md`), provisional until the voltages are
  measured on a real chip.
- The phase of the divider immediately after a change of `sel` is reproduced as measured (§6); the phase immediately
  after a change of the host's prescaler inside the YM2203 is an open point of the OPN project.

## 9. Facts the core implements without a manufacturer source

The reference is admitted for **cycles** (phases, latches, latencies). The facts below are **behaviour**, and no
manufacturer document gives them (YM2149 datasheet and GI data manual both checked). They are in the RTL as measured,
each marked `[NO GREEN SOURCE]`, and they are the ones to settle by measuring a real chip.

| Fact in the RTL | Where | What the manufacturer says |
|---|---|---|
| 17-bit LFSR, x^17 + x^14 + 1, reset state 17'h10000, output = complement of the oldest bit | §4 | "pseudo-random waveforms" `[DS]`, "pseudo random pulse width" `[GI]`: no polynomial, no seed |
| Period 0: tone silent with the flip-flop at 0; NP = 0: noise frozen; EP = 0: one step per tick | §3, §4, §5 | only fT = fM/(16 TP), fN = fM/(16 NP), fE = fM/(256 EP); the case 0 is not covered |
| Envelope: CONT/ALT/HOLD read live at the end of the cycle; value in hold `up ? estep : ~estep`; the posting, taking and clearing rules of the restart request under bus writes | §5 | Table 4 gives the ten shapes; nothing on restarts during writes |
| Reset: seed of the LFSR and internal state after reset | §1, §4 | `/RESET`: registers to 0 `[DS p.3]` |
| Read-back of RE/RF with the port as input returns the pin | §1 | port direction covered; the read of the pin is not written |
| Fixed volume L = 0 → step 1 (the law 2L + 1 extended) and the real voltages of the 32 steps | §2, `00-sources.md` | Fig. 1: labels L15..L9 legible, L8..L0 not; Y axis = the law 2^(−k/4), not measured voltages |

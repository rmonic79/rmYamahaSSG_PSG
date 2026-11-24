# 02 — Save state: the fifteen words

The whole internal state of `rmYM2149` is readable and writable through four ports: `ss_addr` (0..14), `ss_wdata`,
`ss_we` and `ss_rdata`. A read is registered: `ss_rdata` holds word `ss_addr` one clock after the address is
presented, and reading has no side effect. A write with `ss_we = 1` loads the word immediately, with priority over
reset release, bus writes and the clock enable in that clock; the host therefore stops the clock enable and the bus
while it restores, loads the fifteen words in any order, and releases.

A state saved mid-stream and loaded into a fresh instance reproduces the following output **bit for bit** (bench
`sim/`, test S1, with a negative control that skips one word and must fail).

All fields sit inside their 32-bit word; bits not listed read as 0 and are ignored on write.

| Word | Bits | Field | Meaning |
|---|---|---|---|
| 0 | 11:0 / 27:16 | `tp_a`, `tp_b` | tone period registers A, B |
| 1 | 11:0 / 20:16 / 31:24 | `tp_c`, `np`, `r7` | tone period C, noise period, mixer and port direction |
| 2 | 4:0 / 12:8 / 20:16 / 27:24 | `amp_a`, `amp_b`, `amp_c`, `shape` | level registers (M + L3..L0), envelope shape register |
| 3 | 15:0 / 23:16 / 31:24 | `ep`, `r14`, `r15` | envelope period register, port data A, B |
| 4 | 11:0, 12 / 27:16, 28 | `tc_a`, `ff_a`, `tc_b`, `ff_b` | tone counters and output flip-flops A, B |
| 5 | 11:0, 12 / 27:16 | `tc_c`, `ff_c`, `tp_a_l` | tone counter and flip-flop C; latched period A |
| 6 | 11:0 / 27:16 | `tp_b_l`, `tp_c_l` | latched periods B, C |
| 7 | 16:0 / 17 / 18 / 19 / 24:20 / 29:25 | `lfsr`, `nout`, `nupd`, `nff`, `nc`, `np_l` | noise: shift register, output bit, pending update, flip-flop, counter, period in use |
| 8 | 15:0 / 20:16 / 21 / 22 / 27:24 / 28 / 29 / 30 | `ec`, `estep`, `ehold`, `ealt_ph`, `shape_l`, `rst_l`, `eff`, `epend` | envelope: counter, step, hold, inversion, shape in use, restart taken, flip-flop, step pending |
| 9 | 15:0 / 20:16 / 22 / 23 / 27:24 | `ep_l`, `np_l1`, `wr_prev`, `env_restart`, `shape_p` | envelope period in use; noise period first stage; "a write in the previous cen"; restart request; shape taken with the request |
| 10 | 0 / 1 / 6:2 / 17:8 / 19:18, 21:20, 23:22 / 30:26 | `fen_t`, `fen_e`, `eidx_q`, `a`, `mix_a`, `mix_b`, `mix_c`, `k` | frame enables (sel = 0); envelope index of the previous tick (host chips); output A; mixer enables; phase counter |
| 11 | 4:0 / 9:5 / 19:10 / 29:20 | `lv_a`, `lv_b`, `b`, `c` | steps taken A, B; outputs B, C |
| 12 | 12:8 / 23:16 / 24 / 25 / 26 / 30:27 | `lv_c`, `pend_d`, `pend_arm`, `pend_v`, `p13`, `shape_d` | step taken C; pending write (data, arm, valid, from an RD write); shape at the previous fine tick (host chips) |
| 13 | 11:0 / 27:16 | `tp_b_s`, `tp_c_s` | periods of B and C snapshotted at A's tick (YM2203) |
| 14 | 4:0 / 9:5 / 14:10 / 27:16 | `lvl_a`, `lvl_b`, `lvl_c`, `sound` | the exact step outputs; the sum output |

Words 12 and 13 carry state that only moves when the core is inside a host chip (`STANDALONE = 0`); standalone they
read back as the reset values and can be saved and restored all the same.

The host chips that embed this core (the YM2203, YM2610 and YM2608 of rmYamahaFM) map these fifteen words into their
own save-state address space; see that project's documentation.

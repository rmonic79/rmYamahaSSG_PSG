// This file is part of rmYamahaSSG_PSG, a Yamaha YM2149 / AY-3-8910 sound generator in SystemVerilog.
// Copyright (c) 2026 Umberto Parisi (rmonic79)
//
// rmYamahaSSG_PSG is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any
// later version. It is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the
// implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
// more details: LICENSE in the root of the repository, or <https://www.gnu.org/licenses/>.
//
// A commercial license, for use without the obligations of the GPL (for example in closed-source products), is
// available from the author, who can also be contacted for other licensing needs.

// tb_rmYM2149.cpp - the self-contained bench of rmYM2149 (standalone configuration). It needs nothing but the RTL:
// every expectation below is either printed in the manufacturer's datasheet (docs/00-sources.md) or an invariant of
// the core itself. Each check prints PASS or FAIL with its numbers; the program exits non-zero on any FAIL.
//
//   D1  tone frequency       fT = fMaster / (16 TP): the half period of the tone output is 8 TP enables, measured on
//                            the exact step output lvl_a for TP = 1, 2, 16, 255, 4095; TP = 0 is silent.
//   D2  noise frequency      fN = fMaster / (16 NP): the noise output never changes faster than every 16 NP enables and
//                            always at a multiple of it, for NP = 1, 3, 31; and the sequence of noise bits repeats after
//                            exactly 2^17 - 1 shifts with 2^16 - 1 ones, as the complement of a maximal-length 17-bit
//                            shift register must (the datasheet says only "pseudo-random": docs/01 §9).
//   D3  envelope             fE = fMaster / (256 EP): a repeating sawtooth restarts every 256 EP enables for EP = 1,
//                            2, 10; and the 16 values of the shape register RD produce the ten rows of Table 4, step by
//                            step, as a sequence of 5-bit levels over four ramps.
//   D4  levels               the D/A step of a channel is 2L + 1 for a fixed level L, the envelope level E in envelope
//                            mode, 0 when the mixer mutes the channel; the voltage follows the datasheet's law
//                            2^(-k/4) (the provisional table of docs/00); sound = a + b + c.
//   D5  registers            masks on write/read-back (R1/R3/R5 4 bits, R6 5, R8-RA 5, RD 4, others 8); port direction
//                            and read-back of the pin on an input port; all registers 0 after reset.
//   D6  /SEL                 with /SEL low every rate halves: tone half period 16 TP, sample pulse every 16 enables.
//   S1  save state           the fifteen words read from a running instance and loaded into a fresh one reproduce the
//                            following 20,000 enables bit for bit on every output; a negative control that skips word 7
//                            (the noise state) must differ; reading the words has no side effect.
//   I1  determinism          two identical runs give the same fingerprint.
#include "VrmYM2149.h"
#include "verilated.h"
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <vector>
#include <string>

double sc_time_stamp() { return 0; }

static int g_fail = 0, g_pass = 0;
static void verdict(const char* id, bool ok, const char* text) {
    printf("%-4s %s : %s\n", id, ok ? "PASS" : "FAIL", text);
    if (ok) g_pass++; else g_fail++;
}

struct Chip {
    VerilatedContext ctx; VrmYM2149 m;
    uint64_t n = 0;                                            // enables since the release of reset
    Chip() : m(&ctx) {
        m.clk = 0; m.rst_n = 0; m.clk_en = 0; m.bus_en = 0; m.reg_en = 0; m.pend_en = 0; m.pend_clr = 0; m.pend_ok = 0;
        m.pend_addr_v = 0; m.pend_addr = 0; m.pend_keep = 0; m.pend_ld = 0; m.addr = 0; m.cs_n = 1; m.wr_n = 1; m.din = 0;
        m.sel = 1; m.unit = 1; m.ioa_in = 0; m.iob_in = 0; m.ss_addr = 0; m.ss_wdata = 0; m.ss_we = 0; m.eval();
    }
    void clock() { m.clk = 1; m.eval(); m.clk = 0; m.eval(); }
    void reset(int cycles = 4) { m.rst_n = 0; m.clk_en = 1; for (int i = 0; i < cycles; i++) clock(); m.rst_n = 1; m.clk_en = 0; m.eval(); n = 0; }
    void step(int enables = 1) { for (int i = 0; i < enables; i++) { m.clk_en = 1; clock(); m.clk_en = 0; n++; } }
    // a register write takes one enable: cs_n and wr_n low on that enable (the register is updated in it)
    void wr(int reg, int val) { m.addr = reg & 15; m.din = val & 255; m.cs_n = 0; m.wr_n = 0; step(); m.cs_n = 1; m.wr_n = 1; m.eval(); }
    int rd(int reg) { m.addr = reg & 15; m.eval(); return m.dout; }
    // save state: the read is registered (one clock after the address) and has no side effect on the core
    uint32_t ss_rd(int w) { m.ss_addr = w; clock(); return m.ss_rdata; }
    void ss_wr(int w, uint32_t v) { m.ss_addr = w; m.ss_wdata = v; m.ss_we = 1; clock(); m.ss_we = 0; m.eval(); }
    uint64_t snap() const {                                    // every output, folded into one word
        uint64_t h = 1469598103934665603ULL;
        auto mix = [&](uint64_t v) { h ^= v; h *= 1099511628211ULL; };
        mix(m.lvl_a); mix(m.lvl_b); mix(m.lvl_c); mix(m.a); mix(m.b); mix(m.c); mix(m.sound); mix(m.sample);
        mix(m.ioa_out); mix(m.iob_out); mix(m.ioa_oe); mix(m.iob_oe);
        return h;
    }
};

// the voltage table of the datasheet's law, as the RTL declares it (docs/00): round(1023 * 2^(-(31-E)/4)), E0 = 0
static const int DAC[32] = {0, 6, 7, 8, 10, 11, 13, 16, 19, 23, 27, 32, 38, 45, 54, 64, 76, 90, 108, 128, 152, 181, 215, 256,
                            304, 362, 430, 512, 608, 723, 860, 1023};

// ---------------------------------------------------------------- D1 / D6: tone half period on lvl_a
static bool tone_period(Chip& c, int tp, int sel, long long& half_min, long long& half_max, int edges_wanted = 12) {
    c.reset(); c.m.sel = sel;
    c.wr(7, 0x3E);                       // tone A enabled, B and C disabled, noise disabled on all three, ports input
    c.wr(8, 0x0F);                       // fixed level 15: step 31 when the tone is high, 0 when low
    c.wr(0, tp & 255); c.wr(1, tp >> 8);
    long long last = -1; int edges = 0; half_min = 1LL << 40; half_max = -1; int prev = c.m.lvl_a;
    const long long limit = 40LL * 16 * (tp ? tp : 4096) * (sel ? 1 : 2) + 4000;
    for (long long i = 0; i < limit && edges < edges_wanted; i++) {
        c.step();
        if ((int)c.m.lvl_a != prev) {
            prev = c.m.lvl_a;
            if (last >= 0 && edges >= 2) { const long long d = (long long)c.n - last; if (d < half_min) half_min = d; if (d > half_max) half_max = d; }
            last = (long long)c.n; edges++;
        }
    }
    return edges >= edges_wanted;
}

static void tone_checks() {
    char t[200];
    for (int tp : {1, 2, 16, 255, 4095}) {
        Chip c; long long hmin, hmax;
        const bool ok = tone_period(c, tp, 1, hmin, hmax);
        snprintf(t, sizeof t, "tone TP = %4d: half period %lld..%lld enables (datasheet fT = fM / 16 TP: 8 TP = %d)", tp, hmin, hmax, 8 * tp);
        verdict("D1", ok && hmin == 8 * tp && hmax == 8 * tp, t);
    }
    Chip c; c.reset(); c.wr(7, 0x3E); c.wr(8, 0x0F); c.wr(0, 0); c.wr(1, 0);
    int changes = 0; int prev = c.m.lvl_a; for (int i = 0; i < 4000; i++) { c.step(); if ((int)c.m.lvl_a != prev) { prev = c.m.lvl_a; changes++; } }
    snprintf(t, sizeof t, "tone TP = 0: the output is silent (%d changes in 4000 enables; the formula is undefined at 0: the core's choice, docs/01 §9)", changes);
    verdict("D1", changes == 0, t);
}

// ---------------------------------------------------------------- D2: noise
static void noise_checks() {
    char t[220];
    for (int np : {1, 3, 31}) {
        Chip c; c.reset();
        c.wr(7, 0x37);                   // noise A enabled, tones disabled
        c.wr(8, 0x0F); c.wr(6, np); c.step(4);
        // the first interval starts from the arbitrary phase of the counter after the write: intervals are measured from the second change on
        long long last = -1, dmin = 1LL << 40; int changes = 0, off_grid = 0; int prev = c.m.lvl_a;
        for (long long i = 0; i < 400LL * 16 * np && changes < 200; i++) {
            c.step();
            if ((int)c.m.lvl_a != prev) {
                prev = c.m.lvl_a;
                if (last >= 0 && changes >= 2) { const long long d = (long long)c.n - last; if (d < dmin) dmin = d; if (d % (16 * np) != 0) off_grid++; }
                last = (long long)c.n; changes++;
            }
        }
        snprintf(t, sizeof t, "noise NP = %2d: %d changes of the output, shortest interval %lld enables, %d not a multiple of 16 NP = %d (datasheet fN = fM / 16 NP)", np, changes, dmin, off_grid, 16 * np);
        verdict("D2", changes >= 50 && dmin == 16 * np && off_grid == 0, t);
    }
    // sequence length: NP = 1, one shift every 16 enables; the noise bit (passed by the mixer to lvl_a: 31 or 0) is read
    // once per shift; the sequence must repeat after exactly 2^17 - 1 shifts, with 2^16 - 1 ones in a period (the output
    // is the complement of a maximal-length register's bit, which has 2^16 ones)
    Chip c; c.reset(); c.wr(7, 0x37); c.wr(8, 0x0F); c.wr(6, 1);
    c.step(64);
    const int N = (1 << 17) - 1;
    std::vector<uint8_t> bits; bits.reserve(2 * N + 64);
    for (int i = 0; i < 2 * N + 64; i++) { c.step(16); bits.push_back(c.m.lvl_a ? 1 : 0); }
    bool okN = true; for (int i = 0; i < N; i++) if (bits[i] != bits[i + N]) { okN = false; break; }
    int shorter = 0;
    for (int p : {1, 2, 3, 7, 15, 31, 63, 127, 255, 511, 1023, 2047, 4095, 8191, 16383, 32767, 65535}) {
        bool eq = true; for (int i = 0; i < N && eq; i++) if (bits[i] != bits[i + p]) eq = false;
        if (eq) { shorter = p; break; }
    }
    int ones = 0; for (int i = 0; i < N; i++) ones += bits[i];
    snprintf(t, sizeof t, "noise sequence (NP = 1): repeats after 2^17 - 1 = %d shifts: %s; shorter period among 2^k - 1: %s; %d ones in a period (expected %d)", N, okN ? "yes" : "NO", shorter ? "FOUND" : "none", ones, (1 << 16) - 1);
    verdict("D2", okN && shorter == 0 && ones == (1 << 16) - 1, t);
}

// ---------------------------------------------------------------- D3: envelope
// the sequence of levels a shape produces, as the datasheet draws it (Table 4), for `ramps` ramps of 32 steps
static std::vector<int> expected_shape(int rd, int ramps) {
    const bool cont = rd & 8, att = rd & 4, alt = rd & 2, hold = rd & 1;
    std::vector<int> v; bool up = att; bool held = false; int hold_level = 0;
    for (int r = 0; r < ramps; r++) {
        if (held) { for (int i = 0; i < 32; i++) v.push_back(hold_level); continue; }
        for (int i = 0; i < 32; i++) v.push_back(up ? i : 31 - i);
        if (!cont) { held = true; hold_level = 0; }                                 // CONT = 0: flat at minimum after one ramp
        else if (hold) { held = true; hold_level = alt ? (up ? 0 : 31) : (up ? 31 : 0); }   // HOLD: stay at the end, or at the other end if ALT
        else if (alt) up = !up;                                                     // ALT without HOLD: triangle
    }
    return v;
}
static void envelope_checks() {
    char t[240];
    // period: repeating falling sawtooth (RD = 8): the level returns to 31 every 256 EP enables
    for (int ep : {1, 2, 10}) {
        Chip c; c.reset();
        c.wr(7, 0x3F);                   // nothing enabled in the mixer: the channel passes its level
        c.wr(8, 0x10);                   // level from the envelope
        c.wr(11, ep & 255); c.wr(12, ep >> 8); c.step(2); c.wr(13, 0x08);
        // the first ramp still carries steps made with the previous period (EP = 0 after reset): intervals from the third top on
        long long last = -1, dmin = 1LL << 40, dmax = -1; int tops = 0; int prev = c.m.lvl_a;
        for (long long i = 0; i < 12LL * 256 * ep + 2000 && tops < 8; i++) {
            c.step();
            if ((int)c.m.lvl_a != prev) { prev = c.m.lvl_a; if (prev == 31) { if (last >= 0 && tops >= 2) { const long long d = (long long)c.n - last; if (d < dmin) dmin = d; if (d > dmax) dmax = d; } last = (long long)c.n; tops++; } }
        }
        snprintf(t, sizeof t, "envelope EP = %2d, sawtooth: %d ramps, period %lld..%lld enables (datasheet 1/fE = 256 EP = %d)", ep, tops, dmin, dmax, 256 * ep);
        verdict("D3", tops >= 6 && dmin == 256 * ep && dmax == 256 * ep, t);
    }
    // shapes: all 16 register values, EP = 1 (one step every 8 enables), four ramps = 128 levels read once per step.
    // The write of RD posts a restart (it needs an enable without writes before it); the restart is applied two fine
    // ticks later and jumps the level to the start of the ramp: from there one level every 8 enables.
    int bad = 0; std::string badlist;
    for (int rd = 0; rd < 16; rd++) {
        Chip c; c.reset(); c.wr(7, 0x3F); c.wr(8, 0x10); c.wr(11, 1); c.wr(12, 0);
        c.step(8); c.wr(13, rd);
        const int start = (rd & 4) ? 0 : 31;
        int prev = c.m.lvl_a; long long guard = 0; bool found = false;
        while (guard < 400) { c.step(); guard++; if ((int)c.m.lvl_a != prev) { prev = c.m.lvl_a; if (prev == start) { found = true; break; } } }
        std::vector<int> got;
        if (found) for (int i = 0; i < 128; i++) { got.push_back(c.m.lvl_a); c.step(8); }
        const std::vector<int> exp = expected_shape(rd, 4);
        bool ok = found && got.size() == exp.size(); for (size_t i = 0; ok && i < exp.size(); i++) if (got[i] != exp[i]) ok = false;
        if (!ok) { bad++; badlist += std::to_string(rd) + " "; }
    }
    snprintf(t, sizeof t, "envelope shapes: the 16 values of the shape register, four ramps of 32 steps read step by step, %d differ from the ten rows of Table 4%s%s", bad, bad ? ": RD = " : "", badlist.c_str());
    verdict("D3", bad == 0, t);
}

// ---------------------------------------------------------------- D4: levels and voltages
static void level_checks() {
    char t[220]; int bad = 0;
    for (int L = 0; L < 16; L++) {
        Chip c; c.reset(); c.wr(7, 0x3F); c.wr(8, L); c.step(16);
        if ((int)c.m.lvl_a != 2 * L + 1 || (int)c.m.a != DAC[2 * L + 1]) bad++;
    }
    snprintf(t, sizeof t, "fixed level L = 0..15: step 2L + 1 and voltage round(1023 * 2^(-(31 - step) / 4)) on all 16 (%d wrong)", bad);
    verdict("D4", bad == 0, t);
    {   // envelope mode: a rising shape held at the top (RD = 0x0D) gives step 31; a falling one held at the bottom (0x09) gives 0
        Chip c; c.reset(); c.wr(7, 0x3F); c.wr(8, 0x10); c.wr(11, 1); c.wr(12, 0); c.step(8); c.wr(13, 0x0D); c.step(600);
        const int l1 = c.m.lvl_a, a1 = c.m.a;
        c.step(8); c.wr(13, 0x09); c.step(600);
        const int l2 = c.m.lvl_a, a2 = c.m.a;
        snprintf(t, sizeof t, "envelope mode: held at the top step %d voltage %d (expected 31, %d); held at the bottom step %d voltage %d (expected 0, 0)", l1, a1, DAC[31], l2, a2);
        verdict("D4", l1 == 31 && a1 == DAC[31] && l2 == 0 && a2 == 0, t);
    }
    {   // mixer: tone A enabled with period 0 (silent, flip-flop at 0) mutes the channel whatever the level
        Chip c; c.reset(); c.wr(7, 0x3E); c.wr(8, 0x0F); c.wr(0, 0); c.wr(1, 0); c.step(64);
        snprintf(t, sizeof t, "mixer: tone A enabled with TP = 0 mutes the channel: step %d, voltage %d (expected 0, 0)", (int)c.m.lvl_a, (int)c.m.a);
        verdict("D4", c.m.lvl_a == 0 && c.m.a == 0, t);
    }
    {   // the sum of the three channels
        Chip c; c.reset(); c.wr(7, 0x3F); c.wr(8, 15); c.wr(9, 10); c.wr(10, 3); c.step(32);
        const int exp = DAC[31] + DAC[21] + DAC[7];
        snprintf(t, sizeof t, "sound = a + b + c: fixed levels 15, 10, 3 give %d + %d + %d = %d (read %d)", DAC[31], DAC[21], DAC[7], exp, (int)c.m.sound);
        verdict("D4", (int)c.m.sound == exp, t);
    }
}

// ---------------------------------------------------------------- D5: registers, ports, reset
static void register_checks() {
    char t[240];
    static const int MASK[16] = {0xFF, 0x0F, 0xFF, 0x0F, 0xFF, 0x0F, 0x1F, 0xFF, 0x1F, 0x1F, 0x1F, 0xFF, 0xFF, 0x0F, 0xFF, 0xFF};
    Chip c; c.reset();
    int bad = 0; std::string bl;
    for (int r = 0; r < 16; r++) { c.wr(r, 0xFF); if (c.rd(r) != MASK[r]) { bad++; bl += std::to_string(r) + " "; } }
    snprintf(t, sizeof t, "write 0xFF to R0..RF and read back: widths 8/4/8/4/8/4/5/8/5/5/5/8/8/4/8/8 bits (%d wrong%s%s)", bad, bad ? ": R" : "", bl.c_str());
    verdict("D5", bad == 0, t);
    c.wr(7, 0x00); c.m.ioa_in = 0x5A; c.m.iob_in = 0xA5; c.m.eval();
    const bool in_ok = c.rd(14) == 0x5A && c.rd(15) == 0xA5 && c.m.ioa_oe == 0 && c.m.iob_oe == 0;
    c.wr(14, 0x12); c.wr(15, 0x34); c.wr(7, 0xC0);
    const bool out_ok = c.rd(14) == 0x12 && c.rd(15) == 0x34 && c.m.ioa_oe == 1 && c.m.iob_oe == 1 && c.m.ioa_out == 0x12 && c.m.iob_out == 0x34;
    snprintf(t, sizeof t, "I/O ports: as inputs RE/RF read the pins (%s); as outputs they read and drive the registers (%s)", in_ok ? "yes" : "NO", out_ok ? "yes" : "NO");
    verdict("D5", in_ok && out_ok, t);
    c.reset(); bad = 0; for (int r = 0; r < 14; r++) if (c.rd(r) != 0) bad++;
    c.step(64);
    snprintf(t, sizeof t, "after reset: R0..RD read 0 (%d do not), ports input, steps %d/%d/%d, sound %d", bad, (int)c.m.lvl_a, (int)c.m.lvl_b, (int)c.m.lvl_c, (int)c.m.sound);
    verdict("D5", bad == 0 && c.m.ioa_oe == 0 && c.m.iob_oe == 0 && c.m.lvl_a == 0 && c.m.lvl_b == 0 && c.m.lvl_c == 0 && c.m.sound == 0, t);
}

// ---------------------------------------------------------------- D6: /SEL low
static void sel_checks() {
    char t[200];
    Chip c; long long hmin, hmax;
    const bool ok = tone_period(c, 16, 0, hmin, hmax);
    snprintf(t, sizeof t, "/SEL low, TP = 16: half period %lld..%lld enables (the master clock halves: 16 TP = %d)", hmin, hmax, 16 * 16);
    verdict("D6", ok && hmin == 256 && hmax == 256, t);
    long long dmin[2] = {1LL << 40, 1LL << 40}, dmax[2] = {-1, -1}; int pulses[2] = {0, 0};
    for (int s = 0; s < 2; s++) {
        Chip d; d.reset(); d.m.sel = s; long long last = -1;
        for (int i = 0; i < 2000; i++) { d.step(); if (d.m.sample) { if (last >= 0) { const long long e = (long long)d.n - last; if (e < dmin[s]) dmin[s] = e; if (e > dmax[s]) dmax[s] = e; } last = (long long)d.n; pulses[s]++; } }
    }
    snprintf(t, sizeof t, "sample pulse: every %lld..%lld enables with /SEL low (expected 16), every %lld..%lld with /SEL high (expected 8)", dmin[0], dmax[0], dmin[1], dmax[1]);
    verdict("D6", pulses[0] > 100 && dmin[0] == 16 && dmax[0] == 16 && dmin[1] == 8 && dmax[1] == 8, t);
}

// ---------------------------------------------------------------- S1: save state
static void program(Chip& c) {                                 // a busy scenario: three tones, noise on C, envelope on C
    c.wr(0, 0x7B); c.wr(1, 0x01); c.wr(2, 0x3D); c.wr(3, 0x00); c.wr(4, 0x11); c.wr(5, 0x02);
    c.wr(6, 0x05); c.wr(7, 0x18); c.wr(8, 0x0C); c.wr(9, 0x09); c.wr(10, 0x10); c.wr(11, 0x20); c.wr(12, 0x00); c.step(2); c.wr(13, 0x0E);
}
static void savestate_checks() {
    char t[240];
    const int K = 7777, N = 20000;
    for (int variant = 0; variant < 2; variant++) {           // 0 = full restore, 1 = negative control (word 7 skipped)
        Chip x; x.reset(); program(x); x.step(K);
        uint32_t w[15]; for (int i = 0; i < 15; i++) w[i] = x.ss_rd(i);
        Chip y; y.reset();
        for (int i = 0; i < 15; i++) if (!(variant == 1 && i == 7)) y.ss_wr(i, w[i]);
        int first_diff = -1;
        for (int i = 0; i < N; i++) { x.step(); y.step(); if (x.snap() != y.snap()) { first_diff = i; break; } }
        if (variant == 0) {
            if (first_diff < 0) snprintf(t, sizeof t, "save state: 15 words read at enable %d and loaded into a fresh instance: the following %d enables are identical on every output", K, N);
            else snprintf(t, sizeof t, "save state: 15 words read at enable %d and loaded into a fresh instance: FIRST DIFFERENCE at enable %d of %d", K, first_diff, N);
            verdict("S1", first_diff < 0, t);
        } else {
            snprintf(t, sizeof t, "negative control: word 7 (the noise state) left out of the restore: the outputs differ (first at enable %d)", first_diff);
            verdict("S1", first_diff >= 0, t);
        }
    }
    Chip x; x.reset(); program(x); x.step(K); uint64_t h1 = 0; for (int i = 0; i < 2000; i++) { x.step(); h1 ^= x.snap() + (uint64_t)i; }
    Chip z; z.reset(); program(z); z.step(K); for (int i = 0; i < 15; i++) (void)z.ss_rd(i); uint64_t h2 = 0; for (int i = 0; i < 2000; i++) { z.step(); h2 ^= z.snap() + (uint64_t)i; }
    snprintf(t, sizeof t, "reading the save state has no side effect: fingerprint %016llx with the read, %016llx without", (unsigned long long)h2, (unsigned long long)h1);
    verdict("S1", h1 == h2, t);
}

// ---------------------------------------------------------------- I1: determinism
static void determinism_check() {
    char t[120]; uint64_t h[2];
    for (int r = 0; r < 2; r++) { Chip c; c.reset(); program(c); h[r] = 0; for (int i = 0; i < 30000; i++) { c.step(); h[r] ^= c.snap() + (uint64_t)i; } }
    snprintf(t, sizeof t, "two identical runs: fingerprint %016llx = %016llx", (unsigned long long)h[0], (unsigned long long)h[1]);
    verdict("I1", h[0] == h[1], t);
}

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);
    printf("# rmYM2149 self-contained bench (standalone; /SEL high unless stated). Expectations: the YM2149 datasheet and the core's own invariants.\n");
    tone_checks();
    noise_checks();
    envelope_checks();
    level_checks();
    register_checks();
    sel_checks();
    savestate_checks();
    determinism_check();
    printf("\n%d PASS, %d FAIL\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}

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

// tb_dcrm - rmYM2149_dcrm against the C formula, sample by sample.
//
// Reference: the C code given to the software ports (int32, arithmetic shifts), mean with 11 fractional bits, rounded:
//     m += ((x << 11) - m + 512) >> 10;   y = x - ((m + 1024) >> 11);   y saturated to [-256, 255]
// bm_step() is that code as written; Ref::step() is the same formula with the parameters (FRAC, TAU, XW) for the second
// configuration of the bench. The two are checked against each other on every non-negative input of the default one.
// A third control checks the property the formula is chosen for: from 0 and from 255 to every level of the D/A, held
// 40000 strobes, the output ends at exactly 0.
//
// Sequences: silence, steps between every PSG level and back, extremes of the signed range, uniform random input, fast
// level changes (PSG square waves), strobes at irregular intervals with the input changing between them, resets in the
// middle. Checks: y of both instances equal to the reference after every strobe; y never changes between strobes.
// Controls run first: a reference with TAU - 1 must disagree (the comparison sees a difference), and bm_step and
// ref_step must agree. Exit code 0 only if every check holds.
#include "Vdcrm_top.h"
#include "verilated.h"
#include <cstdint>
#include <cstdio>
#include <vector>

double sc_time_stamp() { return 0; }
static int32_t bm_step(int32_t& m, int32_t x) {            // the code for the software ports, as written
    m += ((x << 11) - m + 512) >> 10;
    int32_t y = x - ((m + 1024) >> 11);
    return y < -256 ? -256 : y > 255 ? 255 : y;
}
struct Ref {
    int xw, frac, tau; int32_t m = 0;
    int32_t step(int32_t x) {
        m += ((x * (1 << frac)) - m + (1 << (tau - 1))) >> tau;   // x * 2^FRAC = x << FRAC without the undefined shift of negatives
        int32_t v = x - ((m + (1 << (frac - 1))) >> frac), lo = -(1 << (xw - 1)), hi = (1 << (xw - 1)) - 1;
        return v < lo ? lo : v > hi ? hi : v;
    }
};
static const int PSG_LVL[32] = {0, 0, 1, 2, 3, 3, 4, 5, 6, 7, 8, 9, 11, 13, 15, 17, 21, 25, 29, 33, 40, 48, 56, 64, 77, 93, 109, 127, 155, 186, 220, 255};

static uint32_t rs = 12345;
static uint32_t rnd() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static int32_t rrange(int32_t lo, int32_t hi) { return lo + int32_t(rnd() % uint32_t(hi - lo + 1)); }

struct Ev { int32_t x9, x12; int gap; bool rst; };   // one strobe (or one reset): inputs, idle clocks before it

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);
    std::vector<Ev> seq;
    auto add = [&](int32_t a, int32_t b, int gap = 3) { seq.push_back({a, b, gap, false}); };
    auto rst = [&]() { seq.push_back({0, 0, 2, true}); };
    // 1. silence
    for (int i = 0; i < 6000; i++) add(0, 0);
    // 2. steps: every PSG level, held 4000 strobes, then back to 0 for 4000
    for (int l = 0; l < 32; l++) { for (int i = 0; i < 4000; i++) add(PSG_LVL[l], PSG_LVL[l] * 8); for (int i = 0; i < 4000; i++) add(0, 0); }
    // 3. extremes of the signed range: held, alternating slowly, alternating at every strobe
    for (int i = 0; i < 6000; i++) add(255, 2047);
    for (int i = 0; i < 6000; i++) add(-256, -2048);
    for (int k = 0; k < 20; k++) for (int i = 0; i < 700; i++) add((k & 1) ? -256 : 255, (k & 1) ? -2048 : 2047);
    for (int i = 0; i < 20000; i++) add((i & 1) ? -256 : 255, (i & 1) ? -2048 : 2047);
    rst();
    // 4. uniform random over the whole signed range
    for (int i = 0; i < 200000; i++) add(rrange(-256, 255), rrange(-2048, 2047));
    rst();
    // 5. PSG square waves: two random levels, a random half period of 1..40 strobes, changed every 200..3000 strobes
    for (int blk = 0; blk < 300; blk++) {
        int a = PSG_LVL[rnd() % 32], b = PSG_LVL[rnd() % 32], hp = rrange(1, 40), len = rrange(200, 3000);
        for (int i = 0; i < len; i++) { int v = ((i / hp) & 1) ? b : a; add(v, v * 8 - 1024); }
    }
    // 6. irregular strobes (1..30 idle clocks), input changing between them; resets in the middle
    for (int i = 0; i < 100000; i++) { add(PSG_LVL[rnd() % 32], rrange(-2048, 2047), rrange(1, 30)); if (i % 20011 == 20010) rst(); }

    // controls on the reference alone
    long ctl_bm = 0, ctl_tau = 0; {
        int32_t dm = 0; Ref r{9, 11, 10}, rbad{9, 11, 9};
        for (auto& e : seq) {
            if (e.rst) { dm = 0; r.m = 0; rbad.m = 0; continue; }
            int32_t yb = r.step(e.x9), ybad = rbad.step(e.x9);
            if (e.x9 >= 0) { int32_t ybm = bm_step(dm, e.x9); if (ybm != yb) ctl_bm++; } else dm = r.m;   // keep the two states equal
            if (ybad != yb) ctl_tau++;
        }
    }
    long ctl_zero = 0;
    for (int l = 0; l < 32; l++) for (int from = 0; from < 2; from++) {
        int32_t mm = 0, yy = 0;
        for (int i = 0; i < 40000; i++) yy = bm_step(mm, from ? 255 : 0);
        for (int i = 0; i < 40000; i++) yy = bm_step(mm, PSG_LVL[l]);
        if (yy != 0) ctl_zero++;
    }
    printf("control: output at rest after a step, every level from 0 and from 255: %ld not exactly 0 (expected 0)\n", ctl_zero);
    printf("control: bm_step against ref_step on the non-negative inputs: %ld differences (expected 0)\n", ctl_bm);
    printf("control: reference with TAU 9 against TAU 10: %ld differences (expected > 0)\n", ctl_tau);

    Vdcrm_top* t = new Vdcrm_top;
    auto tick = [&]() { t->clk = 0; t->eval(); t->clk = 1; t->eval(); };
    t->clk = 0; t->rst = 1; t->sample = 0; t->x9 = 0; t->x12 = 0; tick(); t->rst = 0;
    Ref r9{9, 11, 10}, r12{12, 9, 7};
    long n = 0, bad9 = 0, bad12 = 0, held = 0, first = -1;
    int32_t y9 = 0, y12 = 0;
    for (auto& e : seq) {
        for (int g = 0; g < e.gap; g++) {
            t->sample = 0; t->x9 = rrange(-256, 255) & 0x1FF; t->x12 = rrange(-2048, 2047) & 0xFFF; tick();
            if (int32_t(int16_t(t->y9 << 7) >> 7) != y9 || int32_t(int16_t(t->y12 << 4) >> 4) != y12) held++;
        }
        if (e.rst) { t->rst = 1; t->sample = rnd() & 1; tick(); t->rst = 0; r9.m = 0; r12.m = 0; y9 = 0; y12 = 0; continue; }
        t->sample = 1; t->x9 = e.x9 & 0x1FF; t->x12 = e.x12 & 0xFFF; tick();
        y9 = r9.step(e.x9); y12 = r12.step(e.x12);
        int32_t g9 = int32_t(int16_t(t->y9 << 7) >> 7), g12 = int32_t(int16_t(t->y12 << 4) >> 4);
        if (g9 != y9) { if (first < 0) first = n; bad9++; }
        if (g12 != y12) { if (first < 0) first = n; bad12++; }
        n++;
    }
    printf("rmYM2149_dcrm XW 9 FRAC 11 TAU 10: %ld strobes, %ld differences\n", n, bad9);
    printf("rmYM2149_dcrm XW 12 FRAC 9 TAU 7: %ld strobes, %ld differences\n", n, bad12);
    printf("output changed between strobes: %ld times (expected 0)%s\n", held, first >= 0 ? "" : "");
    if (first >= 0) printf("first difference at strobe %ld\n", first);
    bool ok = ctl_zero == 0 && ctl_bm == 0 && ctl_tau > 0 && bad9 == 0 && bad12 == 0 && held == 0;
    printf("RESULT: %s\n", ok ? "PASS" : "FAIL");
    delete t;
    return ok ? 0 : 1;
}

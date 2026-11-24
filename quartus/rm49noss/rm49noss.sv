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

// rm49noss - as rm49test but with the save state disconnected (ss_we = 0, ss_rdata unused): the cost of the core
// alone, every port registered at the pins, so that the fitter reports the true numbers of rmYM2149 alone.
module rm49noss(
    input  logic        clk,
    input  logic        rst_n,
    input  logic        clk_en,
    input  logic [3:0]  addr,
    input  logic        cs_n,
    input  logic        wr_n,
    input  logic [7:0]  din,
    input  logic        sel,
    input  logic [7:0]  ioa_in,
    input  logic [7:0]  iob_in,
    input  logic [3:0]  ss_addr,
    input  logic [31:0] ss_wdata,
    input  logic        ss_we,
    output logic [7:0]  dout,
    output logic [11:0] sound,
    output logic [9:0]  a, b, c,
    output logic [4:0]  lvl_a, lvl_b, lvl_c,
    output logic        sample,
    output logic [7:0]  ioa_out, iob_out,
    output logic        ioa_oe, iob_oe,
    output logic [31:0] ss_rdata
);
    logic        rst_q, cen_q, cs_q, wr_q, sel_q, sswe_q;
    logic [3:0]  addr_q, ssa_q;
    logic [7:0]  din_q, ia_q, ib_q;
    logic [31:0] ssw_q;
    always_ff @(posedge clk) begin
        rst_q <= rst_n; cen_q <= clk_en; cs_q <= cs_n; wr_q <= wr_n; sel_q <= sel; sswe_q <= ss_we;
        addr_q <= addr; ssa_q <= ss_addr; din_q <= din; ia_q <= ioa_in; ib_q <= iob_in; ssw_q <= ss_wdata;
    end
    logic [7:0]  dout_w, ioa_w, iob_w;
    logic [9:0]  a_w, b_w, c_w;
    logic [4:0]  la_w, lb_w, lc_w;
    logic [11:0] snd_w;
    logic        smp_w, oea_w, oeb_w;
    logic [31:0] ssr_w;
    rmYM2149 #(.STANDALONE(1)) u_ssg(
        .clk(clk), .rst_n(rst_q), .clk_en(cen_q), .addr(addr_q), .cs_n(cs_q), .wr_n(wr_q), .din(din_q),
        .sel(sel_q), .unit(2'd1), .bus_en(1'b0), .reg_en(1'b0), .pend_en(1'b0), .pend_clr(1'b0), .pend_ok(1'b0), .pend_addr_v(1'b0), .pend_addr(4'd0), .pend_keep(1'b0), .pend_ld(1'b0), .dout(dout_w), .sound(snd_w), .a(a_w), .b(b_w), .c(c_w), .lvl_a(la_w), .lvl_b(lb_w), .lvl_c(lc_w), .sample(smp_w),
        .ioa_in(ia_q), .ioa_out(ioa_w), .ioa_oe(oea_w), .iob_in(ib_q), .iob_out(iob_w), .iob_oe(oeb_w),
        .ss_addr(4'd0), .ss_wdata(32'd0), .ss_we(1'b0), .ss_rdata(ssr_w));
    always_ff @(posedge clk) begin
        dout <= dout_w; sound <= snd_w; a <= a_w; b <= b_w; c <= c_w; lvl_a <= la_w; lvl_b <= lb_w; lvl_c <= lc_w; sample <= smp_w;
        ioa_out <= ioa_w; iob_out <= iob_w; ioa_oe <= oea_w; iob_oe <= oeb_w; ss_rdata <= 32'd0;
    end
endmodule

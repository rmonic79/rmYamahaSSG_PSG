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

// rmdcrm6 - MEASUREMENT project of rmYM2149_dcrm as a core uses it: six instances (channels A, B, C of two SSGs), input
// {1'b0, 8-bit level}, one sample strobe, every port registered at the pins so that the fitter reports the filters alone.
module rmdcrm6 (
    input  logic        clk,
    input  logic        rst,
    input  logic        sample,
    input  logic [47:0] lv,      // six 8-bit levels
    output logic [53:0] y        // six 9-bit signed outputs
);
    logic        rst_q, smp_q;
    logic [47:0] lv_q;
    logic [53:0] y_w;
    always_ff @(posedge clk) begin rst_q <= rst; smp_q <= sample; lv_q <= lv; y <= y_w; end
    genvar i;
    generate for (i = 0; i < 6; i = i + 1) begin : g_ch
        rmYM2149_dcrm u_dc (.clk(clk), .rst(rst_q), .sample(smp_q), .x({1'b0, lv_q[8*i +: 8]}), .y(y_w[9*i +: 9]));
    end endgenerate
endmodule

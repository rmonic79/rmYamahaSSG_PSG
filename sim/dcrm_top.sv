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

// dcrm_top - bench top of rmYM2149_dcrm: the default configuration (the one used by the cores) and a second one with other
// widths, driven by the same clock, reset and strobe, so that the parameters are checked too.
module dcrm_top (
    input  logic               clk,
    input  logic               rst,
    input  logic               sample,
    input  logic signed [8:0]  x9,
    input  logic signed [11:0] x12,
    output logic signed [8:0]  y9,
    output logic signed [11:0] y12
);
    rmYM2149_dcrm                          u9 (.clk(clk), .rst(rst), .sample(sample), .x(x9),  .y(y9));
    rmYM2149_dcrm #(.XW(12), .FRAC(9), .TAU(7)) u12(.clk(clk), .rst(rst), .sample(sample), .x(x12), .y(y12));
endmodule

# This file is part of rmYamahaSSG_PSG, a Yamaha YM2149 / AY-3-8910 sound generator in SystemVerilog.
# Copyright (c) 2026 Umberto Parisi (rmonic79)
#
# rmYamahaSSG_PSG is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
# License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any
# later version. It is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the
# implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
# more details: LICENSE in the root of the repository, or <https://www.gnu.org/licenses/>.
#
# A commercial license, for use without the obligations of the GPL (for example in closed-source products), is
# available from the author, who can also be contacted for other licensing needs.

# rmYamahaSSG_PSG - self-contained bench of rmYM2149 (Verilator 5.x, C++17). No ROMs, no external cores, no configuration.
#   make test     build and run the two benches: the chip (obj_test/VrmYM2149) and the DC removal filter
#                 rmYM2149_dcrm (obj_dcrm/Vdcrm_top, against the C formula, sample by sample); exits non-zero on any FAIL
#   make test_dcrm   the filter bench alone
#   make lint     Verilator --lint-only of the RTL (the chip and the filter)
#   make clean    remove the build directory
VERILATOR ?= verilator
RTL_DIR   := ../rtl
RTL       := $(RTL_DIR)/rmYM2149.sv
TOP       := rmYM2149
OBJ       := obj_test
VFLAGS    := --cc --exe --build -j 0 -O3 -Wall -Wno-fatal --top-module $(TOP) -I$(RTL_DIR) \
             -CFLAGS "-O2 -std=c++17" -LDFLAGS "-static -static-libgcc -static-libstdc++"

.PHONY: test test_dcrm build lint clean
test: build
	@rc=0; ./$(OBJ)/V$(TOP) || rc=1; ./obj_dcrm/Vdcrm_top || rc=1; exit $$rc
test_dcrm: obj_dcrm/Vdcrm_top
	./obj_dcrm/Vdcrm_top
build: $(OBJ)/V$(TOP) obj_dcrm/Vdcrm_top
obj_dcrm/Vdcrm_top: $(RTL_DIR)/rmYM2149_dcrm.sv dcrm_top.sv tb_dcrm.cpp
	$(VERILATOR) --cc --exe --build -j 0 -O3 -Wall -Wno-fatal --top-module dcrm_top -I$(RTL_DIR) \
	  -CFLAGS "-O2 -std=c++17" -LDFLAGS "-static -static-libgcc -static-libstdc++" \
	  --Mdir obj_dcrm $(RTL_DIR)/rmYM2149_dcrm.sv dcrm_top.sv tb_dcrm.cpp
$(OBJ)/V$(TOP): $(RTL) tb_rmYM2149.cpp
	$(VERILATOR) $(VFLAGS) --Mdir $(OBJ) $(RTL) tb_rmYM2149.cpp
lint:
	$(VERILATOR) --lint-only -Wall --no-std --no-std-waiver -I$(RTL_DIR) --top-module $(TOP) $(RTL)
	$(VERILATOR) --lint-only -Wall --no-std --no-std-waiver -I$(RTL_DIR) --top-module rmYM2149_dcrm $(RTL_DIR)/rmYM2149_dcrm.sv
clean:
	rm -rf $(OBJ) obj_dcrm

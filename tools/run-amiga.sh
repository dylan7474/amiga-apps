#!/bin/bash
# Opens Workbench 3.1 (A1200, 68020) in a window. The disk "Dev" is this repo.
# Needs: Amiberry, a Kickstart 3.1 A1200 ROM ($AMIGA_ROM) and a Workbench folder.
set -eu
A=${AMIGA_DEV:-$HOME/amiga-dev}; ROM=${AMIGA_ROM:-$HOME/claude/amiga-bridge/local/amiga/kick31-a1200.rom}
R=$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)
mkdir -p "$A/run/home"
HOME=$A/run/home XDG_CONFIG_HOME=$A/run/home/.config XDG_DATA_HOME=$A/run/home/.local/share exec amiberry -G -s use_gui=no \
    -s kickstart_rom_file="$ROM" -s chipset=aga -s chipset_compatible=A1200 -s cpu_model=68020 -s cpu_speed=max \
    -s chipmem_size=4 -s fastmem_size=8 -s bsdsocket_emu=true -s nr_floppies=0 \
    -s gfx_fullscreen_amiga=false -s gfx_width_windowed=1440 -s gfx_height_windowed=1136 \
    -s filesystem2=rw,DH0:Workbench:"${WB:-$A/workbench}",0 \
    -s filesystem2=rw,DH1:Dev:"$R",-128 "$@" > "$A/run/amiberry.log" 2>&1

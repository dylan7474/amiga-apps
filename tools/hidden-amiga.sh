#!/bin/bash
# Tests on an Amiga that nobody sees or hears, so it cannot take your mouse.
#   tools/to-stick.sh --dry-run galaxian    makes the disks to test
#   tools/hidden-amiga.sh start             boots copies of them, sound goes to a silent device
#   tools/hidden-amiga.sh do ACTION...      clicks, keys and pictures: see amiga-do.py
#   tools/hidden-amiga.sh stop
# More settings for the emulator: AMIGA_EXTRA="-s serial_port=/dev/ttyUSB0" tools/hidden-amiga.sh start
set -euo pipefail
A=${AMIGA_DEV:-$HOME/amiga-dev}; ROM=${AMIGA_ROM:-$HOME/claude/amiga-bridge/local/amiga/kick31-a1200.rom}
R=$(cd "$(dirname "$(readlink -f "$0")")" && pwd); T=$A/test; SOCK=amiga-test-wl
stop() {
    python3 "$R/amiga-do.py" quit 2>/dev/null || true; sleep 1
    pkill -f "^kwin_wayland --virtual.*$SOCK" || true
    pactl list short modules | awk '/sink_name=amigatest/{print $1}' | xargs -rn1 pactl unload-module
    rm -f "$T/display"
}
silence() {     # PULSE_SINK is ignored on some systems, so move the emulator's sound by hand
    LC_ALL=C pactl list sink-inputs | awk '/^Sink Input/{i=substr($3,2)} /application.name = "amiberry"/{print i}' |
        while read -r id; do pactl move-sink-input "$id" amigatest || true; done
}
case ${1:-} in
start)
    [ -f "$T/new/thea1200_work.vhd" ] || { echo "First run: tools/to-stick.sh --dry-run APP"; exit 1; }
    pgrep -x amiberry >/dev/null && { echo "Amiberry is already running: close it first"; exit 1; }
    stop; mkdir -p "$T/home" "$T/run"; cp "$T"/new/*.vhd "$T/run/"
    printf '#!/bin/bash\necho $DISPLAY > "%s/display"; sleep 3600\n' "$T" > "$T/inner.sh"; chmod +x "$T/inner.sh"
    env -u DISPLAY -u WAYLAND_DISPLAY setsid kwin_wayland --virtual --width 1920 --height 1200 --no-lockscreen \
        --no-global-shortcuts --xwayland --socket $SOCK -- "$T/inner.sh" > "$T/screen.log" 2>&1 &
    for _ in $(seq 20); do [ -s "$T/display" ] && break; sleep .5; done
    D=$(cat "$T/display"); [ -n "$D" ] && [ "$D" != "${DISPLAY:-}" ] || { echo "no hidden screen"; exit 1; }
    pactl load-module module-null-sink sink_name=amigatest >/dev/null
    # the machine's own settings file, plus 2 MB of graphics memory, which it leaves out
    env -u WAYLAND_DISPLAY HOME="$T/home" XDG_CONFIG_HOME="$T/home/.config" XDG_DATA_HOME="$T/home/.local/share" \
    DISPLAY="$D" SDL_VIDEODRIVER=x11 SDL_VIDEO_DRIVER=x11 PULSE_SINK=amigatest setsid timeout 3600 \
    amiberry --log -f "$T/old/thea1200_system.uae" -G -s use_gui=no -s kickstart_rom_file="$ROM" -s chipset=aga \
        -s chipset_compatible=A1200 -s chipmem_size=4 -s nr_floppies=0 -s absolute_mouse=mousehack \
        -s gfx_fullscreen_amiga=false -s gfx_width_windowed=1440 -s gfx_height_windowed=1136 \
        -s hardfile2=rw,DH0:"$T/run/thea1200_system.vhd",0,0,0,512,0,,uae0,0 \
        -s hardfile2=rw,DH1:"$T/run/thea1200_work.vhd",0,0,0,512,0,,uae1,0 ${AMIGA_EXTRA:-} > "$T/amiberry.log" 2>&1 &
    for _ in $(seq 40); do silence; sleep .5; done      # keep at it: the sound is reopened while starting
    echo "Running. Record the sound with: parecord -d amigatest.monitor --file-format=wav x.wav" ;;
do) shift; silence; DISPLAY=$(cat "$T/display") python3 "$R/amiga-do.py" "$@" ;;
stop) stop ;;
*) sed -n '2,8p' "$0" ;;
esac

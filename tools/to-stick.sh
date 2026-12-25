#!/bin/bash
# Puts apps on the THEA1200 USB stick, in the drawer "DJ Apps" on the Work disk.
#
#   tools/to-stick.sh galaxian            build it and put it on the stick
#   tools/to-stick.sh --dry-run galaxian  do everything except write to the stick
#
# Safe by design: it takes a fresh copy of the stick's disks, keeps a backup, lets a
# real AmigaOS (hidden, in Amiberry) copy the files, checks that nothing else on the
# disk changed, and only then writes the Work disk back and reads it again to compare.
set -euo pipefail
A=${AMIGA_DEV:-$HOME/amiga-dev}; ROM=${AMIGA_ROM:-$HOME/claude/amiga-bridge/local/amiga/kick31-a1200.rom}
LABEL=${STICK:-A1200}; DRAWER=${DRAWER:-DJ Apps}
R=$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd); T=$A/test; XDF=$A/venv/bin/xdftool
die() { echo "STOPPED: $*" >&2; exit 1; }
dry=; [ "${1:-}" = --dry-run ] && { dry=1; shift; }
[ $# -gt 0 ] || die "say which app, for example: tools/to-stick.sh galaxian"

DEV=$(lsblk -rpno NAME,LABEL | awk -v l="$LABEL" '$2==l{print $1; exit}')
last=
if [ -z "$DEV" ] && [ -n "$dry" ]; then         # a dry run can do with the newest backup, which may be older than the stick
    last=$(ls -dt "$A"/backups/*/ | while read -r b; do [ -f "$b/thea1200_work.vhd" ] && { echo "$b"; break; }; done)
    [ -n "$last" ] || die "no stick, and no backup to test with"; echo "No stick: testing with the backup $last"
else
    [ -n "$DEV" ] || die "no USB stick called $LABEL is plugged in"
    [ "$(lsblk -dno RM "$DEV")" = 1 ] || die "$DEV is not a removable stick"
fi
mine=
mount_stick() {     # $1 = ro or rw
    M=$(findmnt -no TARGET "$DEV" || true)
    if [ -z "$M" ]; then udisksctl mount -b "$DEV" -o "$1" >/dev/null; mine=1; M=$(findmnt -no TARGET "$DEV"); fi
}
unmount_stick() { sync; if [ -n "$mine" ]; then udisksctl unmount -b "$DEV" >/dev/null; mine=; fi; }
trap unmount_stick EXIT

rm -rf "$T/old" "$T/new" "$T/boot" "$T/x-old" "$T/x-new"
mkdir -p "$T"/{old,new,home,x-old,x-new} "$T"/boot/{C,S,Pay}
if [ -n "$last" ]; then cp "$last"/thea1200_* "$T/old/"
else
    mount_stick ro
    cp "$M"/thea1200_* "$T/old/"
    unmount_stick
    B=$A/backups/$(date +%Y-%m-%d-%H%M%S); mkdir -p "$B"; cp "$T"/old/* "$B/"; echo "Backup: $B"
fi
cp "$T"/old/*.vhd "$T/new/"

cp "$A"/workbench/C/{Copy,Delete,MakeDir,Protect,Wait} "$A/local/AmiQuit" "$T/boot/C/"
script=$T/boot/S/Startup-Sequence; names=()
printf 'FailAt 30\nIf NOT EXISTS "Work:%s"\nC:MakeDir "Work:%s"\nEndIf\n' "$DRAWER" "$DRAWER" > "$script"
for app in "$@"; do
    make -s -C "$R/$app"
    if [ -x "$R/$app/make-drawer.sh" ]; then        # not one program but a whole drawer
        "$R/$app/make-drawer.sh" "$T/boot/Pay"; n=$(ls -t "$T/boot/Pay" | grep -v '\.info$' | head -1); names+=("$n")
        # a drawer icon, with no fixed place; its window opens 320 x 110
        python3 -c 'import sys; d=bytearray(open(sys.argv[1],"rb").read()); d[58:66]=b"\x80\0\0\0"*2; d[82:86]=bytes([1,64,0,110]); open(sys.argv[2],"wb").write(d)' "$A/workbench/Utilities.info" "$T/boot/Pay/$n.info"
        printf 'If EXISTS "Work:%s/%s"\nC:Delete "Work:%s/%s" ALL QUIET FORCE\nEndIf\nC:MakeDir "Work:%s/%s"\nC:Copy "SYS:Pay/%s" "Work:%s/%s" ALL QUIET\nC:Copy "SYS:Pay/%s.info" "Work:%s/%s.info"\nC:Protect "Work:%s/%s/#?" rwed ALL QUIET\n' \
            "$DRAWER" "$n" "$DRAWER" "$n" "$DRAWER" "$n" "$n" "$DRAWER" "$n" "$n" "$DRAWER" "$n" "$DRAWER" "$n" >> "$script"
        continue
    fi
    info=$(ls "$R/$app"/*.info); n=$(basename "$info" .info); names+=("$n")
    cp "$R/$app/$n" "$info" "$T/boot/Pay/"
    printf 'C:Copy "SYS:Pay/%s" "Work:%s/%s"\nC:Copy "SYS:Pay/%s.info" "Work:%s/%s.info"\nC:Protect "Work:%s/%s" rwed\n' \
        "$n" "$DRAWER" "$n" "$n" "$DRAWER" "$n" "$DRAWER" "$n" >> "$script"
done
printf 'C:Wait 2\nC:AmiQuit\n' >> "$script"
HOME=$T/home XDG_CONFIG_HOME=$T/home/.config XDG_DATA_HOME=$T/home/.local/share SDL_VIDEODRIVER=offscreen SDL_VIDEO_DRIVER=offscreen \
timeout -k 5 45 amiberry -G -s use_gui=no -s kickstart_rom_file="$ROM" -s chipset=aga -s chipset_compatible=A1200 \
    -s cpu_model=68020 -s cpu_speed=max -s chipmem_size=4 -s fastmem_size=8 -s nr_floppies=0 -s sound_output=none \
    -s filesystem2=rw,DH0:Inst:"$T/boot",10 -s hardfile2=rw,DH1:"$T/new/thea1200_work.vhd",0,0,0,512,0,,uae1,0 \
    > "$T/install.log" 2>&1 || die "the hidden Amiga did not finish, see $T/install.log"

unpack() { qemu-img convert -O raw "$T/$1/thea1200_work.vhd" "$T/$1.raw"; "$XDF" "$T/$1.raw" open part=0 + unpack "$T/x-$1" >/dev/null; rm "$T/$1.raw"; }
unpack old & p=$!; unpack new; wait $p
for n in "${names[@]}"; do
    if [ -d "$T/boot/Pay/$n" ]; then
        f=$(find "$T/x-new" -ipath "*/$DRAWER/$n" -type d); [ -n "$f" ] || die "$n did not arrive on the disk"
        diff -r -x '*.xdfmeta' "$T/boot/Pay/$n" "$f" || die "$n is damaged on the disk"; continue
    fi
    f=$(find "$T/x-new" -ipath "*/$DRAWER/$n" -type f); [ -n "$f" ] || die "$n did not arrive on the disk"
    cmp "$f" "$T/boot/Pay/$n" || die "$n is damaged on the disk"
done
bad=0
while IFS= read -r line; do             # anything changed that is not one of our apps?
    ok=; for n in "${names[@]}"; do
        shopt -s nocasematch
        [[ $line == *"/$DRAWER/$n"* || $line == *"/$DRAWER: $n"* || $line == *"/$DRAWER': $n"* ]] && ok=1
        shopt -u nocasematch
    done
    [[ $line == *.xdfmeta* || $line == *": $DRAWER" ]] && ok=1
    [ -n "$ok" ] || { echo "unexpected change: $line"; bad=1; }
done < <(diff -rq "$T/x-old" "$T/x-new" || true)
[ $bad = 0 ] || die "something else on the Work disk changed, so the stick was left alone"
echo "Installed on the copy and checked: ${names[*]}"
[ -z "$dry" ] || { echo "Dry run: the stick was not changed. Disks for testing: $T/new"; exit 0; }

mount_stick rw
cmp -s "$T/old/thea1200_work.vhd" "$M/thea1200_work.vhd" || die "the stick changed while we worked"
cp "$T/new/thea1200_work.vhd" "$M/"
unmount_stick
mount_stick ro
cmp "$T/new/thea1200_work.vhd" "$M/thea1200_work.vhd" || die "the stick does not match! Restore from $B"
unmount_stick
echo "Done: ${names[*]} in Work:$DRAWER. You can unplug the stick."

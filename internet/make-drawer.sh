#!/bin/bash
# Makes the drawer "Internet" in $1: AmiTCP 3.0b2 (GNU, from Aminet comm/net) set up for our Pico modem.
set -euo pipefail
H=$(cd "$(dirname "$0")" && pwd); L=${AMIGA_DEV:-$HOME/amiga-dev}/local/amitcp; A=$L/x/AmiTCP-3.0b2; D=$1/Internet
if [ ! -d "$A" ]; then
    mkdir -p "$L/x"; curl -sfL -o "$L/AmiTCP-bin-30b2.lha" https://aminet.net/comm/net/AmiTCP-bin-30b2.lha
    (cd "$L/x"; lha xq ../AmiTCP-bin-30b2.lha)
fi
[ ! -e "$D" ] || { echo "$D is already there"; exit 1; }
mkdir -p "$D"/{bin,db,l,libs,networks}
cp "$A/AmiTCP" "$A/COPYING" "$A/COPYRIGHTS" "$D/"
for b in arp finger ifconfig netstat offline online ping resolve route ncftp SynClock stopnet; do cp "$A/bin/$b" "$D/bin/"; done
cp "$A"/libs/usergroup.library "$D/libs/"; cp "$A/export/Devs/Networks/rhslip.device" "$D/networks/"
cp "$A"/db/{AmiTCP.config,inet.access,protocols,rpc,services,hosts,netdb} "$D/db/"
echo 'slip dev=AmiTCP:networks/rhslip.device' > "$D/db/interfaces"
echo 'serial.device 0 115200 10.77.0.2 MTU=1006' > "$D/db/rhslip0.config"
printf 'HOST 10.77.0.2 a1200.home a1200\nHOST 10.77.0.1 pico.home pico\nDOMAIN home\nNAMESERVER 10.77.0.1\n' > "$D/db/netdb-myhost"
cp "$H/Go online" "$H/Phobos drive" "$H/Start every time" "$H/Phobos login" "$D/"; cp "$H/startup" "$D/db/"; cp "$H/shell" "$D/db/"; cp "$H/Fetch" "$H/Telnet" "$H/Drive" "$H/NetTime" "$H/PicoCheck" "$D/bin/"
# SSH: BebboSSH by Stefan Franke, GNU licence 3, from Aminet comm/net
B=${L%/*}/ssh
if [ ! -d "$B/x/bebbossh" ]; then
    mkdir -p "$B/x"; curl -sfL -o "$B/bebbossh.lha" https://aminet.net/comm/net/bebbossh.lha; (cd "$B/x"; lha xqf ../bebbossh.lha)
fi
for b in bebbossh bebboscp bebbosshkeygen bebborand; do cp "$B/x/bebbossh/$b" "$D/bin/"; done
# They ask for bsdsocket.library 4, but use nothing that AmiTCP 3 lacks: ask for 3
python3 -I - "$D/bin/bebbossh" "$D/bin/bebboscp" <<'P'
import sys
for f in sys.argv[1:]:
    b = open(f, 'rb').read(); old = bytes.fromhex('700443fafb0e4eaefdd8')
    assert b.count(old) == 1, f
    open(f, 'wb').write(b.replace(old, bytes.fromhex('700343fafb0e4eaefdd8')))
P
cp "$B/x/bebbossh/libbebbocrypt.library020" "$D/libs/libbebbocrypt.library"     # THEA1200 is a 68020
cp "$B/x/bebbossh/bebbossh.readme" "$D/bebbossh.readme"; cp "$B/x/bebbossh/LICENSE" "$D/bebbossh.LICENSE"
# Network drive: smb2-handler (LGPL/GPL) and filesysbox.library by Fredrik Wikstrom, from Aminet
N=${L%/*}/netdrive
for p in disk/misc/smb2fs.m68k-amigaos:xs util/libs/filesysbox.m68k-amigaos:xf; do
    x=$N/${p#*:}; f=${p%:*}
    if [ ! -d "$x" ]; then mkdir -p "$x"; curl -sfL -o "$N/${f##*/}.lha" "https://aminet.net/$f.lha"; (cd "$x"; lha xqf "../${f##*/}.lha"); fi
done
cp "$N/xs/smb2fs/L/smb2-handler.020" "$D/l/smb2-handler"; cp "$N/xf/filesysbox/Libs/filesysbox.library.020" "$D/libs/filesysbox.library"
cp "$N/xs/smb2fs/COPYING" "$D/smb2fs.COPYING"; cp "$N/xs/smb2fs/LICENCE-libsmb2" "$D/libsmb2.LICENCE"; cp "$N/xf/filesysbox/LICENSE.APL" "$D/filesysbox.LICENSE"
cat > "$D/READ ME" <<'T'
Internet for THEA1200 through a Pico modem on the USB port. Double-click "Go online".
AmiTCP/IP 3.0b2 is by the AmiTCP/IP Group, GNU licence 2, see COPYING and COPYRIGHTS.
Source: Aminet comm/net/AmiTCP-src-30b2.lha. Nothing outside this drawer is changed.
T
python3 "$H/make-icon.py" "$D/Go online.info"; cp "$D/Go online.info" "$D/Phobos drive.info"; cp "$D/Go online.info" "$D/Start every time.info"
python3 "$H/make-icon.py" "$D/db/startup.info" DONOTWAIT STARTPRI=-10
python3 "$H/make-icon.py" "$D/Phobos login.info" "WINDOW=CON:0/20/720/440/Phobos/CLOSE"

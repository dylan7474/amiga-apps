#!/bin/bash
# Makes the drawer "Internet" in $1: AmiTCP 3.0b2 (GNU, from Aminet comm/net) set up for our Pico modem.
set -euo pipefail
H=$(cd "$(dirname "$0")" && pwd); L=${AMIGA_DEV:-$HOME/amiga-dev}/local/amitcp; A=$L/x/AmiTCP-3.0b2; D=$1/Internet
if [ ! -d "$A" ]; then
    mkdir -p "$L/x"; curl -sfL -o "$L/AmiTCP-bin-30b2.lha" https://aminet.net/comm/net/AmiTCP-bin-30b2.lha
    (cd "$L/x"; lha xq ../AmiTCP-bin-30b2.lha)
fi
[ ! -e "$D" ] || { echo "$D is already there"; exit 1; }
mkdir -p "$D"/{bin,db,libs,networks}
cp "$A/AmiTCP" "$A/COPYING" "$A/COPYRIGHTS" "$D/"
for b in arp finger ifconfig netstat offline online ping resolve route ncftp SynClock stopnet; do cp "$A/bin/$b" "$D/bin/"; done
cp "$A"/libs/usergroup.library "$D/libs/"; cp "$A/export/Devs/Networks/rhslip.device" "$D/networks/"
cp "$A"/db/{AmiTCP.config,inet.access,protocols,rpc,services,hosts,netdb} "$D/db/"
echo 'slip dev=AmiTCP:networks/rhslip.device' > "$D/db/interfaces"
echo 'serial.device 0 115200 10.77.0.2 MTU=1006' > "$D/db/rhslip0.config"
printf 'HOST 10.77.0.2 a1200.home a1200\nHOST 10.77.0.1 pico.home pico\nDOMAIN home\nNAMESERVER 10.77.0.1\n' > "$D/db/netdb-myhost"
cp "$H/Go online" "$D/"; cp "$H/shell" "$D/db/"; cp "$H/Fetch" "$H/Telnet" "$D/bin/"
cat > "$D/READ ME" <<'T'
Internet for THEA1200 through a Pico modem on the USB port. Double-click "Go online".
AmiTCP/IP 3.0b2 is by the AmiTCP/IP Group, GNU licence 2, see COPYING and COPYRIGHTS.
Source: Aminet comm/net/AmiTCP-src-30b2.lha. Nothing outside this drawer is changed.
T
python3 "$H/make-icon.py" "$D/Go online.info"

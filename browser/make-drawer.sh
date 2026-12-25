#!/bin/bash
# Makes the drawer "Browser" in $1: AWeb 3.5.09 (AWeb Public License) and the ClassAct 2 parts it needs, both from Aminet.
set -euo pipefail
H=$(cd "$(dirname "$0")" && pwd); W=${AMIGA_DEV:-$HOME/amiga-dev}/local/web; D=$1/Browser
get() {     # get PATH FOLDER
    [ -d "$W/$2" ] && return; mkdir -p "$W/$2"; curl -sfL -o "$W/${1##*/}" "https://aminet.net/$1"; (cd "$W/$2"; lha xqf "../${1##*/}")
}
get comm/www/aweb3.5.09_68k_20070721.lha xd; get dev/gui/ClassAct2Demo.lha xc
[ ! -e "$D" ] || { echo "$D is already there"; exit 1; }
mkdir -p "$D/Settings"; S=$W/xd/AWeb_APL
cp -r "$S"/{AWeb,AWebCFG,AWebJS,aweblib,AWebPlugin,Charsets,Images,README,apl.txt} "$D/"; rm -rf "$D/AWebPlugin/Docs"
cp "$H"/Settings/* "$D/Settings/"        # AWeb's own names, from its source: awebcommon/defprefs.c
cp -r "$W/xc/ClassAct/Classes" "$D/Classes"; mv "$D/Classes/gadgets/layout.gadget.020" "$D/Classes/gadgets/layout.gadget"
cp "$W/xc/ClassAct/License.doc" "$D/Classes/ClassAct.License"
find "$D" -name '*.info' -delete; chmod -R u+rwX "$D"
cp "$H/Web browser" "$H/start.html" "$D/"
python3 "$H/../internet/make-icon.py" "$D/Web browser.info"

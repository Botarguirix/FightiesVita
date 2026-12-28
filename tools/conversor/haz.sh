#!/usr/bin/env bash
# FightiesConversor.exe a partir del motor con hueco (build/plantilla/eboot_plantilla.bin). Todo sale en build/conversor.
#   haz.sh             programa, con la comprobacion del resultado (convierte una vez para saber la huella)
# Necesita MSYS2 UCRT64 y VitaSDK (solo quien lo compila; quien lo usa no necesita nada).
set -e; cd "$(dirname "$0")/../.."; export PATH=/c/msys64/ucrt64/bin:/c/vitasdk/bin:$PATH; O=build/conversor; mkdir -p $O; V=${VERSION:-0.3.0-alpha}; AQ=tools/conversor
python $AQ/plantilla.py $O 15029248 174592
vita-mksfoex -s APP_VER=00.04 -s TITLE_ID=FIGH00001 "Fighties" $O/param.sfo
A=(); for f in runner/vita/fuentes/*; do A+=(-a "$f=fuentes/$(basename "$f")"); done
rm -f $O/plantilla.vpk; vita-pack-vpk -s $O/param.sfo -b build/plantilla/eboot_plantilla.bin "${A[@]}" -a runner/vita/sce_sys/livearea/contents/template.xml=sce_sys/livearea/contents/template.xml $O/plantilla.vpk
cat > $O/app.manifest <<'M'
<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
<trustInfo xmlns="urn:schemas-microsoft-com:asm.v3"><security><requestedPrivileges><requestedExecutionLevel level="asInvoker" uiAccess="false"/></requestedPrivileges></security></trustInfo>
<application xmlns="urn:schemas-microsoft-com:asm.v3"><windowsSettings><activeCodePage xmlns="http://schemas.microsoft.com/SMI/2019/WindowsSettings">UTF-8</activeCodePage></windowsSettings></application>
</assembly>
M
printf '1 24 "%s/app.manifest"\nVPK RCDATA "%s/plantilla.vpk"\n' $O $O > $O/r.rc; windres $O/r.rc $O/r.o
for f in emit x86dec; do gcc -O2 -w -c tools/directo/$f.c -o $O/$f.o & done
for f in convert convert_vsd stbimpl; do g++ -std=gnu++17 -O3 -DNDEBUG -w -DCONVERSOR -c runner/src/$f.cpp -o $O/$f.o & done
for f in logica datos imagenes; do g++ -std=gnu++17 -O3 -DNDEBUG -Wall -Wno-misleading-indentation -I$O -c $AQ/$f.cpp -o $O/$f.o & done; wait
enlaza() { printf '#define VERSION "%s"\n#define SHA_EBOOT "%s"\n' "$V" "$1" > $O/version.inc
  g++ -std=gnu++17 -O2 -Wall -Wno-misleading-indentation -I$O -c $AQ/conversor.cpp -o $O/conversor.o && g++ -static -s -o $O/FightiesConversor.exe $O/{conversor,logica,datos,imagenes,convert,convert_vsd,stbimpl,emit,x86dec,r}.o -lz -lshell32 -ladvapi32; }
enlaza ""; [ -n "$SOLO" ] && exit 0
$O/FightiesConversor.exe "${JUEGO:-work/mac/Fighties.app}" --sin-pausa --salida $O/prueba | tail -4; S=$(tr -d '\r' < $O/prueba/registro.txt | sed -n 's/^programa //p'); [ ${#S} = 64 ]; enlaza "$S"; echo "huella $S"; ls -la $O/FightiesConversor.exe

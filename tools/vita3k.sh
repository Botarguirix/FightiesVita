#!/usr/bin/env bash
# Vita3K propio de este proyecto (build/vita3k). Uso: vita3k.sh instalar VPK | datos | correr [segundos]
cd "$(dirname "$0")/../build/vita3k" || exit 1
D=fs/ux0/data/fighties; R=../..
case $1 in
datos) mkdir -p $D/game $D/save; cp -ru $R/work/datos/vsdata $D/; cp -u $R/work/mac/Fighties.app/Contents/Resources/*.ogg $D/game/ 2>/dev/null; cp -u $R/work/mac/Fighties.app/Contents/MacOS/Fighties $D/; du -sh $D;;
instalar) P=$(cygpath -w "$(realpath "$OLDPWD/$2" 2>/dev/null || realpath "$2")"); cd emu; timeout 60 ./Vita3K.exe --frontend sdl "$P" > ../instalar.log 2>&1; ls ../fs/ux0/app;;
correr) cd emu; timeout ${2:-50} ./Vita3K.exe --frontend sdl -r FIGH00001 > ../correr.log 2>&1; echo rc $?;;
esac

#!/usr/bin/env bash
# VPK que se convierte solo (sin nada del juego). Antes: motor.sh y conversor/haz.sh (de este sale la huella del resultado).
set -e; cd "$(dirname "$0")/../.."; export VITASDK=C:/vitasdk PATH=/c/vitasdk/bin:/c/msys64/ucrt64/bin:$PATH; O=build/autoconv; mkdir -p "$O"; V=${VERSION:-0.3.0-alpha}
python tools/conversor/plantilla.py $O 15029248 174592
cmake -S tools/autoconv -B $O/m -G Ninja -DCMAKE_TOOLCHAIN_FILE=C:/vitasdk/share/vita.toolchain.cmake -DCMAKE_BUILD_TYPE=Release -DNATIVAS_DIR="$(cygpath -m "$PWD/$O")" > $O/cmake.log
ninja -C $O/m -j ${HILOS:-4} > $O/ninja.log 2>&1 || { grep -m20 -i error $O/ninja.log; exit 1; }
tr -d '\r' < build/conversor/prueba/registro.txt | sed -n 's/^programa //p' | tr -d '\n' > $O/huella.txt; [ "$(wc -c < $O/huella.txt)" = 64 ]
vita-mksfoex -s APP_VER=00.04 -s TITLE_ID=FIGH00001 -d ATTRIBUTE2=12 "Fighties" $O/param.sfo
A=(); for f in runner/vita/fuentes/*; do A+=(-a "$f=fuentes/$(basename "$f")"); done
vita-pack-vpk -s $O/param.sfo -b $O/m/eboot.bin -a build/plantilla/eboot_plantilla.bin=motor.bin -a $O/huella.txt=huella.txt "${A[@]}" \
  -a runner/vita/sce_sys/livearea/contents/template.xml=sce_sys/livearea/contents/template.xml $O/FightiesVita-$V.vpk
ls -la $O/*.vpk

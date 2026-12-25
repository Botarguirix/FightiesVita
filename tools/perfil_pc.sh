#!/usr/bin/env bash
# Muestrea en el PC la pelea de cob_0 (fotogramas DESDE..HASTA). Uso: perfil_pc.sh NOMBRE [desde hasta]
cd "$(dirname "$0")/.." || exit 1; n=work/mu/$1; mkdir -p $n; cp work/rutas/cob_0/save/fightiessavegame.sav $n/ 2>/dev/null
VS_MUESTREO=$n/m.txt,${2:-3100},${3:-4400} VS_SOLOFOTOS=${SOLO-1} T=110 bash tools/pc.sh $n ${MODO:---turbo} --det 7 $(cat work/teclas_cob0.txt) --shot 3400 $n/a.bmp --shot 4000 $n/b.bmp --frames $((${3:-4400}+5)) > $n/log.txt 2>&1
export PATH=/c/msys64/ucrt64/bin:$PATH; python tools/muestreo.py $n/m.txt | tee $n/perfil.txt; python tools/hoja.py $n/hoja.png 2 $n/a.bmp $n/b.bmp

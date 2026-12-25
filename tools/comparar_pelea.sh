#!/usr/bin/env bash
# Pelea de 4 determinista: la huella del estado de vsrunner.exe debe ser identica a la de vsrunner_base.exe. No dibuja, y la referencia
# se guarda (work/huella_base_N.txt; borrarla si cambia vsrunner_base.exe). Uso: comparar_pelea.sh [fotogramas]
cd "$(dirname "$0")/.." || exit 1; export PATH=/c/msys64/ucrt64/bin:$PATH; R=work/mac/Fighties.app/Contents; N=${1:-5000}; B=work/huella_base_$N.txt
una() { D=work/cmpp_$1; mkdir -p $D; cp work/partida_todo.sav $D/fightiessavegame.sav
  VS_SOLOFOTOS=1 timeout 110 build/pc/$1.exe work/datos/vsdata $R/Resources $D --yyc $R/MacOS/Fighties --turbo --det 7 --hash 25 $(cat work/teclas_cob0.txt) --shot $((N-1)) $D/f.bmp --frames $N > $D.log 2>&1
  grep -i "^hash" $D.log > $D.txt; }
[ -s $B ] || { una vsrunner_base; [ $(wc -l < work/cmpp_vsrunner_base.txt) = $((N/25)) ] && cp work/cmpp_vsrunner_base.txt $B; } &
una vsrunner & wait
wc -l < $B; wc -l < work/cmpp_vsrunner.txt; cmp $B work/cmpp_vsrunner.txt && echo IGUALES

#!/usr/bin/env bash
# Combates de 4 en los 10 escenarios con personajes distintos; 3 a la vez. Uso: cobertura.sh DESDE HASTA
cd "$(dirname "$0")/.." || exit 1
una() { k=$1; if [ $k -lt 4 ]; then L="l$((4-k))"; elif [ $k -gt 4 ]; then L="r$((k-4))"; else L=1; fi
 a=$((k%5+1)); v=$([ $((k%2)) = 0 ] && echo d || echo 1)
 bash tools/ruta.sh cob_$k a 100 a 150 a 60 e 40 r$a $v a 60 e 40 l$a $v a 60 e 40 r$((k+1)) d a 60 f $([ $k -ge 5 ] && echo d) r$((k%7+1)) a 230 $L 30 a 300 f 400 x e b2 a h x b 300 f 600 f 900 f; }
for ((i=$1;i<=$2;i+=3)); do for j in 0 1 2; do [ $((i+j)) -le $2 ] && una $((i+j)) & done; wait; done

#!/usr/bin/env bash
# Un combate (contra 1 rival de la maquina) con cada personaje de la rejilla, usando golpes y especiales. Uso: personajes.sh DESDE HASTA (0..31)
# Rejilla: 0..2 fila de arriba, 3..17 fila media, 18..31 fila baja. El jugador 1 empieza en la columna 6 de la fila media.
cd "$(dirname "$0")/.." || exit 1
una() { k=$1; if [ $k -lt 3 ]; then M="l6 u"; [ $k -lt 2 ] && M="l6 u l$((2-k))"; else if [ $k -lt 18 ]; then c=$((k-3)); M=""; else c=$((k-18)); M="d"; fi
   [ $c -lt 6 ] && M="$M l$((6-c))"; [ $c -gt 6 ] && M="$M r$((c-6))"; fi
 PARTIDA=work/partida_todo.sav T_MAX=600 bash tools/ruta.sh pj_$k a 100 a 150 a 60 e 40 a 60 l $M 60 f a 230 a 420 f x b u x u b d x d b r x r b h x 40 f a x b a d x a u b e 60 f 400 f; }
for ((i=$1;i<=$2;i+=4)); do for j in 0 1 2 3; do [ $((i+j)) -le $2 ] && una $((i+j)) & done; wait; done

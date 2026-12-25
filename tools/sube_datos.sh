#!/usr/bin/env bash
# Dentro de WSL: sube los datos del juego (sin save/) en una sola pasada. Uso: sube_datos.sh LANZADOR
A=$1; D=/mnt/d/Proyectos/FightiesVita/build/vita3k/fs/ux0/data/fighties; R=ux0:data/fighties; cd "$D" || exit 1
timeout 60 $A fs mkdir --yes $R </dev/null >/dev/null 2>&1
find . -mindepth 1 -type d ! -path './save*' | sort | sed 's#^\./##' | while read -r d; do timeout 60 $A fs mkdir --yes "$R/$d" </dev/null >/dev/null 2>&1; done
n=0; while read -r f; do
  for k in 1 2 3; do timeout 200 $A fs upload --yes "$D/$f" "$R/$f" </dev/null 2>&1 | tail -1 | grep -q '"verified":true' && { n=$((n+1)); break; }; [ $k = 3 ] && echo "FALLO $f"; done
done < <(find . -type f ! -path './save*' | sed 's#^\./##')
echo "subidos y verificados: $n"

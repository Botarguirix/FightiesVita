#!/usr/bin/env bash
# Recorrido rapido en PC. Uso: ruta.sh NOMBRE PASO...   Paso: a=aceptar b=atras/especial u d l r=cruceta x=golpe s=start e=rodar h=dash, f=foto, N=esperar N fotogramas
# Cada tecla dura 6 y deja 24 fotogramas. Empieza en el menu principal ya listo (fotograma 1220). VACIO=1: partida nueva. GUIONES en work/rutas/NOMBRE
cd "$(dirname "$0")/.." || exit 1; n=$1; shift; D=work/rutas/$n; mkdir -p "$D/save"; t=1230; k=0; A=(--key 1000 32)
if [ -n "$VACIO" ]; then for f in "$D"/save/*; do [ -f "$f" ] && mv "$f" "$D/$(basename "$f").previo"; done; fi
[ -n "$PARTIDA" ] && cp "$PARTIDA" "$D/save/fightiessavegame.sav"
G="$D/guion.txt"; echo "1000 boton 0x4000 6" > "$G"
declare -A T=([a]=32 [b]=68 [u]=38 [d]=40 [l]=37 [r]=39 [x]=83 [s]=27 [e]=65 [h]=16) V=([a]=0x4000 [b]=0x2000 [u]=0x10 [d]=0x40 [l]=0x80 [r]=0x20 [x]=0x8000 [s]=0x8 [e]=0x100 [h]=0x200)
for p in "$@"; do case $p in
 f) t=$((t+10)); k=$((k+1)); q=$(printf %02d $k); A+=(--shot $t "$D/$q.bmp"); echo "$t foto r$q" >> "$G"; t=$((t+6));;
 [0-9]*) t=$((t+p));;
 *) c=${p:0:1}; r=${p:1}; r=${r:-1}; while [ "$r" -gt 0 ]; do A+=(--key $t ${T[$c]}); echo "$t boton ${V[$c]} 6" >> "$G"; t=$((t+30)); r=$((r-1)); done;; esac; done
echo "$((t+10)) fin" >> "$G"
VS_SOLOFOTOS=1 T=${T_MAX:-50} bash tools/pc.sh "$D/save" --turbo --det 7 "${A[@]}" --frames $((t+8)) > "$D/log.txt" 2>&1
F=("$D"/[0-9][0-9].bmp); py -3 tools/hoja.py "$D/hoja.png" ${COLS:-4} "${F[@]:0:$k}"
echo "$n: $(tail -1 "$D/log.txt" | cut -c1-80)"; grep -aE "\[yyc\]|FALLO|warn|\[aviso|sin hacer|sin sop" "$D/log.txt" | sed -n '21,$p' | cut -c1-200

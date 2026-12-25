#!/usr/bin/env bash
# Arranca el juego en el PC. Uso: tools/pc.sh CARPETA_PARTIDA [opciones de vsrunner]
cd "$(dirname "$0")/.." || exit 1
export PATH=/c/msys64/ucrt64/bin:$PATH
R=work/mac/Fighties.app/Contents; S=$1; shift; mkdir -p "$S"
timeout ${T:-60} build/pc/vsrunner.exe ${DATOS:-work/datos/vsdata} $R/Resources "$S" --yyc $R/MacOS/Fighties "$@"

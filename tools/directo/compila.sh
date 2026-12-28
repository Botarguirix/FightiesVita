#!/usr/bin/env bash
# Logica del juego con el traductor directo -> build/gml_directo/libmomogml.a (vale para -DMOMO_GML_PREBUILT). Necesita work/mixta/gen (generar_logica.py).
cd "$(dirname "$0")/../.." || exit 1
export PATH=/c/vitasdk/bin:/c/msys64/ucrt64/bin:$PATH
G=work/mixta/gen; W=work/directo; O=build/gml_directo; M=${1:-work/mac/Fighties.app/Contents/MacOS/Fighties}; mkdir -p $W $O
C="-O2 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -Itools/mixta -I$G"
gcc -O2 tools/directo/{directo,emit,x86dec}.c -o $W/directo.exe || exit 1
python tools/directo/prepara.py $G/macdb.pickle "$M" $G $W/lista.tsv ${ATAJOS-work/mixta/atajos_juego.inc} && $W/directo.exe "$M" $W/lista.tsv $W/juego || exit 1
arm-vita-eabi-gcc -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -x assembler-with-cpp "-DDF(a)=F_##a" "-DDIRECTO_BIN=\"$W/juego.bin\"" -c $W/juego.S -o $O/juego.o &&
arm-vita-eabi-gcc $C -c tools/directo/dasm.S -o $O/dasm.o && arm-vita-eabi-gcc $C -Wall -c tools/directo/dslow.c -o $O/dslow.o && arm-vita-eabi-gcc $C -w -c $G/xl_tabla.c -o $O/tabla.o || exit 1
rm -f $O/libmomogml.a; arm-vita-eabi-ar rcs $O/libmomogml.a $O/{juego,dasm,dslow,tabla}.o && ls -la $O/libmomogml.a

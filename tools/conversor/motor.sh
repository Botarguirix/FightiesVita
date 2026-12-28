#!/usr/bin/env bash
# El motor con el hueco de la logica vacio -> build/plantilla/eboot_plantilla.bin (sin nada del juego: tampoco los atajos privados). Despues, haz.sh.
#   PERFIL=build/vita_dir motor.sh     usa el perfil (.gcda) de otra compilacion con VS_PGO; sin PERFIL, compilacion normal
set -e; cd "$(dirname "$0")/../.."; export VITASDK=C:/vitasdk PATH=/c/vitasdk/bin:/c/msys64/ucrt64/bin:$PATH; P=build/plantilla; mkdir -p $P/hueco
C="-O2 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -Itools/mixta"
python tools/conversor/plantilla.py $P/hueco 15029248 174592
arm-vita-eabi-gcc $C -c $P/hueco/hueco.S -o $P/hueco/hueco.o; arm-vita-eabi-gcc $C -c tools/conversor/tabla_hueco.c -o $P/hueco/tabla.o
arm-vita-eabi-gcc $C -c tools/directo/dasm.S -o $P/hueco/dasm.o; arm-vita-eabi-gcc $C -c tools/directo/dslow.c -o $P/hueco/dslow.o
rm -f $P/libhueco.a; arm-vita-eabi-ar rcs $P/libhueco.a $P/hueco/{hueco,tabla,dasm,dslow}.o; M=$P/m; mkdir -p $M
if [ -n "$PERFIL" ]; then (cd "$PERFIL" && find CMakeFiles -name '*.gcda' -exec cp --parents {} "$OLDPWD/$M/" \;); fi
cmake -S runner -B $M -G Ninja -DCMAKE_TOOLCHAIN_FILE=C:/vitasdk/share/vita.toolchain.cmake -DCMAKE_CXX_FLAGS=-DFV_PUBLICO -DMOMO_GML_PREBUILT="$(cygpath -m "$PWD/$P/libhueco.a")" ${PERFIL:+-DVS_PGO=usa} > $P/cmake.log
ninja -C $M -j ${HILOS:-4} vsvita > $P/ninja.log 2>&1 || { tail -20 $P/ninja.log; exit 1; }
vita-elf-create $M/vsvita $P/motor.velf; vita-make-fself $P/motor.velf $P/eboot_plantilla.bin   # sin -c: el hueco tiene que quedar a la vista
ls -la $P/eboot_plantilla.bin

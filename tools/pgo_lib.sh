#!/usr/bin/env bash
# Logica traducida con perfil -> build/gml_pgo/libmomogml.a. Uso: pgo_lib.sh gen|usa [procesos]. Los archivos que no salen en work/pgo_archivos.txt se cogen de build/gml_vita (-Os)
cd "$(dirname "$0")/.." || exit 1; export PATH=/c/vitasdk/bin:/c/msys64/ucrt64/bin:$PATH
G=work/mixta/gen; O=build/gml_pgo; mkdir -p $O
[ $1 = gen ] && X="-Os -fprofile-arcs -fprofile-update=single" || X="${OPTPGO:--Os} -fprofile-use -fprofile-correction -Wno-coverage-mismatch -Wno-missing-profile"
{ echo 'rule cc'; echo "  command = arm-vita-eabi-gcc $X -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -marm -DXL_NOCHECK -w -fno-strict-aliasing -fno-tree-vectorize -Itools/mixta -I$G -c \$in -o \$out"
  echo 'rule ar'; echo '  command = arm-vita-eabi-ar rcs $out @$out.rsp'; echo '  rspfile = $out.rsp'; echo '  rspfile_content = $in'
  L=""; for f in $G/xl_*.c; do b=$(basename $f .c); if grep -qx $b work/pgo_archivos.txt; then echo "build $O/$b.o: cc $f"; L="$L $O/$b.o"; else L="$L build/gml_vita/$b.o"; fi; done
  echo "build $O/libmomogml.a: ar$L"; } > $O/build.ninja
rm -f $O/libmomogml.a; ninja -f $O/build.ninja -j ${2:-5} | tail -2

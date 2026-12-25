#!/usr/bin/env bash
# Compila la logica traducida para la Vita -> build/gml_vita/libmomogml.a (se puede cortar y seguir). Uso: compilar_vita.sh [procesos]
cd "$(dirname "$0")/../.." || exit 1
export PATH=/c/vitasdk/bin:/c/msys64/ucrt64/bin:$PATH
G=work/mixta/gen; O=${GMLDIR:-build/gml_vita}; mkdir -p $O
{ echo 'rule cc'; echo "  command = arm-vita-eabi-gcc ${OPT:--Os} -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -marm -DXL_NOCHECK -w -fno-strict-aliasing -fno-tree-vectorize -Itools/mixta -I$G -c \$in -o \$out"
  echo 'rule ar'; echo '  command = arm-vita-eabi-ar rcs $out @$out.rsp'; echo '  rspfile = $out.rsp'; echo '  rspfile_content = $in'
  L=""; for f in $G/xl_*.c; do o=$O/$(basename $f .c).o; echo "build $o: cc $f | tools/mixta/xlrt_mac.h $G/xl_decl.h"; L="$L $o"; done
  echo "build $O/libmomogml.a: ar$L"; } > $O/build.ninja
ninja -f $O/build.ninja -j ${1:-4}; echo EXIT=$?

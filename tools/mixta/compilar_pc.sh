#!/usr/bin/env bash
# Compila la logica traducida para PC -> work/mixta/gen/libgml.a.  Uso: compilar_pc.sh [procesos]
cd "$(dirname "$0")/../.." || exit 1
export PATH=/c/msys64/ucrt64/bin:$PATH
G=work/mixta/gen; O=build/gml_pc; mkdir -p $O
{ echo 'rule cc'; echo "  command = gcc -O1 -w -fno-strict-aliasing -fno-tree-vectorize -Itools/mixta -I$G -c \$in -o \$out"
  echo 'rule ar'; echo '  command = ar rcs $out @$out.rsp'; echo '  rspfile = $out.rsp'; echo '  rspfile_content = $in'
  L=""; for f in $G/xl_*.c; do o=$O/$(basename $f .c).o; echo "build $o: cc $f | tools/mixta/xlrt_mac.h $G/xl_decl.h"; L="$L $o"; done
  echo "build $G/libgml.a: ar$L"; } > $O/build.ninja
ninja -f $O/build.ninja -j ${1:-4}; echo EXIT=$?

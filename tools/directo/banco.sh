#!/usr/bin/env bash
# banco.sh [fotogramas]: misma pelea, logica compilada (referencia) contra logica directa en ARM simulado. Necesita compila.sh y build/pc.
cd "$(dirname "$0")/../.." || exit 1; export PATH=/c/msys64/ucrt64/bin:$PATH; W=work/directo; O=$W/banco; mkdir -p $O; N=${1:-600}
python - <<'P' || exit 1
import re,os
s=open('work/directo/juego.S').read(); tam=os.path.getsize('work/directo/juego.bin')
W=re.findall(r'^\.word (\w+),(\w+)',s,re.M); D=re.findall(r'^\.thumb_set DF\((\w+)\),g_direct\+(\d+)',s,re.M); isla=tam-16*len(W)
T={'h_entry':'T_TRAP','h_slow':'T_SLOW','h_icall':'T_ICALL','h_cvtt':'T_CVTT','h_trap':'T_TRAP','h_fld64':'T_FLD64','h_fld32':'T_FLD32','h_fstp64':'T_FSTP64','h_fstp32':'T_FSTP32','h_vrd3':'T_VRD3','h_vrd12':'T_VRD12','h_vwr3':'T_VWR3','h_vwr12':'T_VWR12'}
K={'h_nat':'T_NAT','h_atajo':'T_ATAJO','h_atajol':'T_ATAJOL'}
o='enum { T_TRAP, T_NAT, T_ATAJO, T_ATAJOL, T_ICALL, T_SLOW, T_CVTT, T_FLD64, T_FLD32, T_FSTP64, T_FSTP32, T_VRD3, T_VRD12, T_VWR3, T_VWR12 };\n#define SIM_TAM %uu\n#define SIM_ISLA %uu\n'%(tam,isla)
o+=''.join('extern void %s();\n'%a for a,b in W if b!='0')+'static const struct { int tipo; void (*f)(); } isla[] = {'+','.join('{%s,%s}'%((T[a],0) if b=='0' else (K[b],a)) for a,b in W)+'};\n'
open('work/directo/banco/sim_tabla.h','w').write(o)
open('work/directo/banco/envuelve.c','w').write('#include "xlrt_mac.h"\nvoid sim_corre(CPU*,uint32_t);\n'+''.join('void F_%s(CPU*c){sim_corre(c,%du);}\n'%(a,int(d)+8) for a,d in D))
P
C="-std=gnu11 -O2 -w -Itools/mixta -Iwork/mixta/gen -I$O -Itools/directo"
gcc $C -O3 -march=native -ffp-contract=off -c tools/directo/simula.c -o $O/simula.o & gcc $C -O1 -c $O/envuelve.c -o $O/envuelve.o & gcc $C -c tools/directo/dslow.c -o $O/dslow.o & gcc $C -c work/mixta/gen/xl_tabla.c -o $O/tabla.o & wait
rm -f $O/libsim.a; ar rcs $O/libsim.a $O/{simula,envuelve,dslow,tabla}.o || exit 1
L=$(ninja -C build/pc -t commands vsrunner | tail -1 | tr -d '\r' | sed 's#.*c++.exe##; s# && cd .*##; s#[^ ]*libgml.a#../../'$O'/libsim.a#; s#-o vsrunner.exe#-o ../../build/pc/vsrunner_sim.exe#; s#\\#/#g'); (cd build/pc && eval "g++ $L") || exit 1
R=work/mac/Fighties.app/Contents
# una PROGRAMA TECLAS: deja la huella en work/cmpp_PROGRAMA_TECLAS.txt
una() { D=work/cmpp_$1_$2; mkdir -p $D; cp work/partida_todo.sav $D/fightiessavegame.sav
  VS_SOLOFOTOS=1 DIRECTO_BIN=$W/juego.bin timeout ${T:-900} build/pc/$1.exe work/datos/vsdata $R/Resources $D --yyc $R/MacOS/Fighties --turbo --det 7 --hash ${P:-25} $(cat work/teclas_$2.txt) --frames $N > $D.log 2>&1; echo "$1 $2: salida $?"; grep -ai "^hash" $D.log > $D.txt; }
for t in ${TECLAS:-cob0}; do una vsrunner $t & una vsrunner_sim $t & done; wait
for t in ${TECLAS:-cob0}; do grep -a "\[sim\]" work/cmpp_vsrunner_sim_$t.log | head -8; python - $t <<'P'
import sys
a,b=[dict((l.split()[1],l.split()[3]) for l in open(f'work/cmpp_{n}_{sys.argv[1]}.txt')) for n in('vsrunner','vsrunner_sim')]
c=[k for k in b if k in a]; d=[int(k) for k in c if a[k]!=b[k]]; print(sys.argv[1],len(c),'comparadas de',len(a),'ultima',c[-1] if c else '-','IGUALES' if c and not d else f'DISTINTAS {len(d)}, primera {min(d)}' if d else 'NADA')
P
done

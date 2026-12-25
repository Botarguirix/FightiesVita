#!/usr/bin/env bash
# Misma partida determinista con vsrunner_base.exe y vsrunner.exe: la huella del estado debe ser identica. Uso: comparar.sh [fotogramas]
cd "$(dirname "$0")/.." || exit 1; export PATH=/c/msys64/ucrt64/bin:$PATH
R=work/mac/Fighties.app/Contents; N=${1:-3600}
K="--key 1000 32 --key 1200 40 --key 1300 32 --key 1450 40 --key 1480 40 --key 1520 32 --key 1700 32 --key 1850 32 --key 2000 32 --key 2150 32 --hold 2450 39 60 --key 2520 83 --key 2560 32 --key 2600 68 --hold 2650 37 80 --key 2760 83"
for e in vsrunner_base vsrunner; do
  mkdir -p work/cmp_$e; rm -rf work/cmp_$e/*
  YYC_MEMORIA=300 timeout 58 build/pc/$e.exe work/datos/vsdata $R/Resources work/cmp_$e --yyc $R/MacOS/Fighties --turbo --det 7 --hash 25 $K --frames $N > work/cmp_$e.log 2>&1 &
done; wait
for e in vsrunner_base vsrunner; do grep -i "hash\|huella" work/cmp_$e.log > work/cmp_$e.txt; wc -l < work/cmp_$e.txt; done
cmp work/cmp_vsrunner_base.txt work/cmp_vsrunner.txt && echo IGUALES

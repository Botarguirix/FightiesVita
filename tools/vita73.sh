#!/usr/bin/env bash
# Sube datos, VPK y guion a la Vita reservada (lanzador en WSL). Uso: vita73.sh datos | vpk | a ORDEN...
cd "$(dirname "$0")/.." || exit 1; export MSYS_NO_PATHCONV=1
A=${AGENTE:?define AGENTE con el lanzador de tu consola}
agente() { wsl.exe -d Ubuntu -e bash -c "timeout ${T:-600} $A $*" 2>&1; }
W() { echo "/mnt/d/Proyectos/FightiesVita/$1"; }
D=build/vita3k/fs/ux0/data/fighties
case $1 in
datos) agente "fs mkdir --yes ux0:data/fighties" | tail -c 120
  (cd $D && find . -mindepth 1 -type d ! -path './save*') | sed 's#^\./##' | while read -r d; do agente "fs mkdir --yes ux0:data/fighties/$d" </dev/null | grep -o '"status":"[a-z_]*"'; done
  (cd $D && find . -type f ! -path './save*') | sed 's#^\./##' | while read -r f; do echo "$f $(agente "fs upload --yes '$(W $D/$f)' 'ux0:data/fighties/$f'" </dev/null | grep -o '"status":"[a-z_]*"' | tail -1)"; done ;;
vpk) n=fighties-$(date +%H%M).vpk; agente "fs upload --yes $(W build/vita/vsvita.vpk) ux0:data/fighties/$n" | tail -c 200; agente "app install --yes ux0:data/fighties/$n --timeout 300" | tail -c 300 ;;
a) shift; agente "$@" ;;
esac

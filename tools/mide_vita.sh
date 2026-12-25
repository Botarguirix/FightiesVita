#!/usr/bin/env bash
# Instala un VPK en la Vita reservada, juega la pelea de work/guion_medir.txt y trae el registro. Uso: AGENTE=... mide_vita.sh VPK NOMBRE
cd "$(dirname "$0")/.." || exit 1; export MSYS_NO_PATHCONV=1; P=/mnt/d/Proyectos/FightiesVita; O=work/v3k/c79; mkdir -p $O
cat > work/mide_$2.sh <<X
A=$AGENTE; R=ux0:data/fighties; ok() { tail -1 | grep -oE '"(status|verified|installed|message)":[^,}]*' | tr '\n' ' '; echo; }
timeout 60 \$A system snapshot | grep -oE '"foreground":\{"kind":"[a-z]*"' | grep -q none || { echo "hay algo abierto en la consola: no sigo"; exit 1; }
timeout 60 \$A fs mkdir --yes \$R/save >/dev/null 2>&1
timeout 90 \$A fs upload --yes --overwrite $P/work/partida_todo.sav \$R/save/fightiessavegame.sav | ok
timeout 90 \$A fs upload --yes --overwrite $P/${GUION:-work/guion_medir.txt} \$R/save/guion.txt | ok
${SINMUESTREO:+timeout 60 \$A fs move --yes \$R/save/sampler \$R/save/sampler_off_$2 | ok}
${MUESTREO:+timeout 60 \$A fs upload --yes --overwrite $P/work/guion_medir.txt \$R/save/sampler | ok}
timeout 400 \$A fs upload --yes $P/$1 \$R/$2.vpk | ok
timeout 400 \$A app install --yes \$R/$2.vpk --timeout 300 | ok
timeout 60 \$A app launch FIGH00001 | ok
sleep ${ESPERA:-88}
# la sesion del agente se descuelga a veces con el juego abierto (UNKNOWN_CA): reconectar, sin emparejar
for k in 1 2 3 4 5 6 7 8; do r=\$(timeout 25 \$A system snapshot 2>&1); echo "\$r" | grep -q '"kind":"none"' && break; echo "\$r" | grep -q '"foreground"' || { timeout 60 \$A session connect 2>&1 | grep -o "Session accepted"; }; sleep 4; done
timeout 100 \$A fs download \$R/save/vsrunner.log $P/$O/$2.log | ok
X
sed -i 's/\r$//' work/mide_$2.sh; wsl.exe -d Ubuntu -e bash $P/work/mide_$2.sh </dev/null
python tools/resumen_vita.py $O/$2.log

# Checkpoint (28-12-2026)

**En curso:** VPK que se convierte solo (`tools/autoconv`, `build/autoconv/FightiesVita-0.3.0-alpha.vpk`). Probado en Vita3K y en la 73 (✅). Publicado como 0.3.0-alpha con el
convertidor de PC.

- **Versión:** 0.3.0-alpha. En GitHub van el VPK que se prepara solo (sin nada del juego) y el convertidor de PC; el juego preparado es personal.
- **Copias personales en este PC** (ignoradas por git): `work/fighties_manual.vpk` (la de jugar, con ONLINE), `work/fighties_pruebas.vpk` y el
  zip para otra Vita en `build/zip_vita/`.
- **En las consolas:** el «Fighties» normal de la 73, la 76 y la 79 es la versión anterior, sin ONLINE ni el sonido nuevo. «Fighties Pruebas»
  está al día en la 73 y la 79.
- **Restos en `ux0:data/fighties/save/` de la 79:** fotos `r01`–`r05.bmp` y `guion_12272059.off`. La 73 quedó limpia el 28-12.
- **Sin probar en la Vita:** todos los modos, sesión de 60 minutos, oír el sonido, combate en línea hasta el final.

## Pendiente en la consola
1. Antes de tocar una consola: turno en VitaTurnos y permiso del usuario.
2. Instalar `work/fighties_manual.vpk` y probar a mano el sonido y ONLINE.
3. [CPU-bound] El dibujo del que se une en línea cuesta el doble (10 ms frente a 5): mirar qué hace al leer los mensajes (`runner/src/lobby.cpp`).
4. El resto de pendientes, en [ROADMAP.md](ROADMAP.md).

Compilar la versión personal rápida: `ninja -C build/vita_pgo` y `tools/dos_vpk.py`. El convertidor público no lleva los atajos privados.

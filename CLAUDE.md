# Fighties PS Vita: reglas del proyecto

**Leer primero:** [reglas básicas de todos los ports](../_VitaComun/conocimiento/20_REGLAS_BASICAS.md), luego el
[índice común](../_VitaComun/conocimiento/00_INDICE.md) y el estado en [docs/ROADMAP.md](docs/ROADMAP.md).

## Trato con el usuario
- Hablar en español y sin tecnicismos. El usuario dice qué quiere y qué ve; la IA hace la ingeniería.
- Prioridad: **jugabilidad** y un port completo.
- Preguntar antes de cada commit, push o release, y antes de cada descarga (nombre, origen y tamaño).
- Ante un fallo: diagnóstico, arreglo y nueva prueba, en ese orden.

## Orden de trabajo
1. **Primero, completo en Vita3K**; después, la consola.
2. Nada «funciona» hasta verlo en la Vita. Lo visto solo en PC o Vita3K se marca 🖥️.
3. Tras cada build: instalar, capturar y contar en una o dos frases qué se ve y si cumple.

## Vita3K
- Carpeta exclusiva: `build/vita3k/` (`emu/`, `fs/` y `config.yml` con su propio `pref-path`).
- No usar ni modificar la de otros proyectos. Cerrar solo los procesos que haya lanzado esta sesión.

## Objetivos
- **60 FPS fijos** (aprobado por el usuario el 24-12-2026).
- Relojes 500/222 MHz: los sube el usuario (más calor y posible desgaste).
- Pico < 381 MiB de RAM y < 112 MiB de VRAM; audio < 1 ms por frame. Decirlo en cada build con la carga de cada núcleo.
- Registro de rendimiento y errores con `[CPU-bound]`, `[GPU-bound]`, `[VMEM-bound]`, `[RAM-bound]` o `[bandwidth-bound]` y la causa.

## Protección de Steam
- El `Fighties.exe` de Windows tiene el código cifrado por la protección de Steam. **No descifrarlo, ni volcarlo de memoria,
  ni usar herramientas que la quiten.**
- Si otra edición oficial también está protegida, parar y decírselo al usuario.

## Consolas
- El usuario ofrece las 73, 74, 75, 76 y 79. Seguir [los turnos](../_VitaComun/guias/TURNOS_DE_VITAS.md): pedir, reservar, usar, soltar y avisar.
- No tocar una consola reservada por otro proyecto ni `ur0:tai/config.txt`.

## Archivos
- Nada del juego ni derivado de él (código traducido, datos, arte) en el repositorio ni en un VPK público: solo en `work/` o `build/`,
  que se ignorarán en git.
- No tocar otros proyectos. Lo reutilizable se copia aquí.
- Lo útil para otros ports se añade a `_VitaComun` sin cambiar lo escrito por otros.

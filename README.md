# Fighties PSVITA

**ULTRA IA VIBECODED!**

[Español](#español) · [English](#english)

![Mapa de controles de PS Vita / PS Vita control map](docs/controls.png)

## Español

Port nativo de **Fighties** para PS Vita: un motor propio en C++ con vitaGL, no un emulador. Los datos y la lógica del juego salen
de **tu copia legal**; aquí no hay nada del juego.

**Versión 0.1.0-alpha** · Title ID `FIGH00001` · Estado: alfa, en desarrollo.

- ✅ Visto en la Vita (444/222 MHz, con botones automáticos): título a 60, combate de 3 a unos 58,5 FPS de media con bajadas a 54, y
  el modo ONLINE del juego entre dos consolas por Wi-Fi local (casi siempre a 60, con bajadas a 46 en la que se une).
- 🖥️ Visto solo en Vita3K o PC: supervivencia, tutorial, tienda, grúa, editor de niveles, LiveArea y partidas de 3 y 4.
- ⬜ Sin probar en la Vita: combate de 4, todos los modos, una hora seguida de juego, oír el sonido y una partida en línea completa.

El detalle está en [docs/ROADMAP.md](docs/ROADMAP.md).

### 🤖 Proyecto 100 % "vibecoded"

**Todo** (código, herramientas, pruebas y documentación) lo ha escrito una IA con Claude Code. El usuario dirige y prueba en la
consola. Puede haber errores que nadie haya revisado a mano.

| Modelo de IA | Uso |
|---|---|
| **Claude Opus 5.6** (Anthropic) | Modelo principal: diseño, código, depuración y documentación |
| **Claude Sonnet 5.6** (Anthropic) | Tareas concretas |
| **Claude Haiku 5.5** (Anthropic) | Tareas concretas |

### ⚠️ Aviso legal

- **Este proyecto NO apoya, promueve ni facilita la piratería.** Hace falta tu propia copia legal de Fighties en Steam. No pidas ni
  compartas archivos del juego.
- El repositorio **no incluye el juego**: ni código, ni gráficos, ni música, ni textos, ni ejecutable.
- El VPK que se compila lleva dentro la lógica del juego traducida desde tu copia: es **solo para uso personal y no se comparte**.
- Fighties pertenece a sus autores. Proyecto de fans, sin ánimo de lucro y sin relación con ellos, con Valve ni con Sony. Tener una
  copia no da permiso para redistribuirla.
- El ejecutable de Windows lleva la protección de Steam. Este proyecto no la toca ni la quita: usa la edición oficial de Mac, que no
  la lleva.

### Versión de Steam necesaria

| Dato | Valor |
|---|---|
| Juego | Fighties, App ID **362810** |
| Build probada | 1033497 (1.0.0.26) |
| Edición | Mac: depot **362812**, manifiesto `414440804964233834` |
| `Fighties` (ejecutable de Mac, 21 396 004 bytes) | `11ca15ba82d5f3f7b85edc546dc0ed8fdda96c6614dc2f220bcfa8625fb2a37f` |
| `game.ios` (33 264 324 bytes) | `889a842e1ff5807dc537fa1560acf890c24dc9045c79cbc18363af526561067c` |

```powershell
Get-FileHash "Fighties.app\Contents\MacOS\Fighties" -Algorithm SHA256
```

### Requisitos

- PS Vita o PS TV con HENkaku/Enso, VitaShell y `ur0:data/libshacccg.suprx`.
- El port pide los relojes de serie (500/222 MHz). Subirlos es decisión tuya: más calor y más desgaste.

### Instalación

En [Releases](https://github.com/Botarguirix/FightiesVita/releases) está el **convertidor**, no un VPK: el VPK lleva la lógica del
juego traducida, así que cada persona genera el suyo en su PC.

1. Instala en Windows, en estas mismas carpetas:
   - Python 3 y numpy (`py -3 -m pip install numpy`).
   - [MSYS2](https://www.msys2.org) en `C:\msys64`, y en su terminal UCRT64:
     `pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-zlib`
   - [VitaSDK](https://vitasdk.org) en `C:\vitasdk`, con sus bibliotecas (vitaGL, vitaShaRK, libvorbis…).
2. Consigue la edición de **Mac** de tu copia de Steam (tabla de arriba).
3. Descomprime el convertidor en una ruta corta, abre `CONVERTIR.bat` y arrastra la carpeta `Fighties.app`. Si se corta, vuelve a
   abrirlo y sigue.
4. En `work/para_la_vita/` quedan el VPK y la carpeta de datos: copia `fighties` a `ux0:data/` e instala el VPK con VitaShell.

Los datos van así:

```
ux0:data/fighties/Fighties   ejecutable de Mac
ux0:data/fighties/vsdata/    datos convertidos
ux0:data/fighties/game/      músicas .ogg de Contents/Resources
ux0:data/fighties/save/      tus partidas (se crea sola)
```

### Controles

| Botón | Acción |
|---|---|
| Cruceta / stick izquierdo | Moverse |
| ✕ | Saltar / aceptar |
| □ | Golpe normal |
| ○ | Especial / volver |
| L | Rodar; en la selección de personaje, añadir un rival |
| R | Correr (dash) |
| START | Pausa |
| SELECT + L + R | Menú MODS: jugar por Wi-Fi, rendimiento, letra y tamaño del texto |

Editor de niveles: el stick mueve el puntero, un dedo pone y dos dedos borran.
La imagen se rehace con `python -I tools/make_controls.py`.

**De 2 a 4 consolas:** todas en la misma red Wi-Fi, con la misma compilación. Dentro del juego, VERSUS > ONLINE: una crea la sala
(CREATE) y las demás entran (JOIN). También se puede desde MODS, eligiendo el mismo número de Vitas en todas.

### Compilar

Lo normal es usar `CONVERTIR.bat`. A mano, necesitas Windows con MSYS2 (UCRT64: gcc, binutils, cmake, ninja, SDL2 y vorbis), Python 3 con numpy y VitaSDK en `C:/vitasdk`.
En Git Bash, desde la carpeta del repositorio:

```bash
export VITASDK=C:/vitasdk PATH=/c/vitasdk/bin:/c/msys64/ucrt64/bin:$PATH
APP=RUTA/Fighties.app                                                   # tu copia de Mac

# 1. Datos del juego -> datos/fighties (se copia entera a ux0:data/)
cmake -S runner -B build/pc -G Ninja
ninja -C build/pc vsconv lz4comp
python tools/convertir_datos.py $APP datos

# 2. Lógica del juego -> work/mixta/gen (fuera de git)
python tools/mixta/generar_logica.py $APP/Contents/MacOS/Fighties
bash tools/mixta/compilar_vita.sh 4                                     # lo más largo

# 3. VPK -> build/vita/vsvita.vpk (solo uso personal)
cmake -S runner -B build/vita -G Ninja -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake \
      -DMOMO_GML_PREBUILT=$PWD/build/gml_vita/libmomogml.a
ninja -C build/vita
```

Para jugar en el PC (pruebas): `bash tools/mixta/compilar_pc.sh 4 && ninja -C build/pc vsrunner`.

Los datos convertidos se han comparado con los que ya funcionan en la consola y son idénticos.

La versión medida en la consola lleva además unos atajos de rendimiento derivados del juego, que no se publican. Sin ellos irá más
lenta.

### Créditos

- **Fighties** y todo su contenido: sus autores.
- VitaSDK, vitaGL y vitaShaRK (Rinnegatamante), libvorbis, SDL2, stb.
- Letras libres con licencia SIL OFL 1.1: ver `runner/vita/fuentes/LICENCIAS_OFL.txt`.

### Documentación

- [docs/ROADMAP.md](docs/ROADMAP.md): estado, medidas y pendientes.
- [docs/ESTRUCTURA_REPOS.md](docs/ESTRUCTURA_REPOS.md): guía común de estos repositorios.
- [runner/ORIGEN.md](runner/ORIGEN.md): de dónde sale el motor.

## English

Native PS Vita port of **Fighties**: a custom C++ engine using vitaGL, not an emulator. Game data and logic come from **your own legal
copy**; this repository contains nothing from the game.

**Version 0.1.0-alpha** · Title ID `FIGH00001` · Alpha, in development.

- ✅ Seen on a real Vita (444/222 MHz, scripted input): title at 60, 3-fighter match averaging about 58.5 FPS with dips to 54, and the
  game's own ONLINE mode between two consoles over local Wi-Fi (mostly 60, dips to 46 on the joining console).
- 🖥️ Seen only on Vita3K or PC: survival, tutorial, shop, crane game, level editor, LiveArea and 3–4 player matches.
- ⬜ Not tested on a real Vita: 4-fighter matches, every mode, long sessions, sound by ear, a full online match to the end.

**100% vibecoded:** all code, tools, tests and documentation were written by an AI with Claude Code: **Claude Opus 5.6** (main model),
**Claude Sonnet 5.6** and **Claude Haiku 5.5** (specific tasks). The user directs and tests on the console. Expect unreviewed mistakes.

**Legal notice:** this project does NOT support piracy. You need your own legal Steam copy of Fighties. The repository does not include
the game. A VPK you build contains game logic translated from your copy: it is **for personal use only and must not be shared**.
Fighties belongs to its authors; this is a non-profit fan project, not affiliated with them, Valve or Sony. The Windows executable is
protected by Steam; this project does not touch that protection and uses the official, unprotected Mac edition.

**Required Steam version:** App ID 362810, build 1033497, Mac depot 362812, manifest `414440804964233834`. Hashes are in the table
[above](#versión-de-steam-necesaria).

**Controls:** ✕ jump/accept · □ normal attack · ○ special/back · L roll (adds an AI opponent in character select) · R dash · START pause ·
SELECT+L+R mods menu.

**Build and install:** [Releases](https://github.com/Botarguirix/FightiesVita/releases) has the **converter**, not a VPK. Install Python 3
with numpy, MSYS2 (UCRT64 gcc, cmake, ninja, zlib) in `C:\msys64` and VitaSDK with its libraries in `C:\vitasdk`. Run `CONVERTIR.bat` and
drop your Mac `Fighties.app` on it. Then copy `work/para_la_vita/ux0_data/fighties` to `ux0:data/` and install the VPK with VitaShell.
Not tested on a clean PC.

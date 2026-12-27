# Fighties PSVITA

**ULTRA IA VIBECODED!**

[Español](#español) · [English](#english)

![Mapa de controles de PS Vita / PS Vita control map](docs/controls.png)

## Español

Port nativo de **Fighties** para PS Vita: un motor propio en C++ con vitaGL, no un emulador. Los datos y la lógica del juego salen
de **tu copia legal**; aquí no hay nada del juego.

**Versión 0.1.0-alpha** · Title ID `FIGH00001` · Estado: en pruebas.

- ✅ Visto en la Vita (444/222 MHz, versión del 25-12-2026 por la mañana): título a 60 y combate de 3 a 58,5–59,6 pasos por
  segundo, con bajadas a 54.
- 🖥️ Visto solo en Vita3K o PC: supervivencia, tutorial, tienda, grúa, editor de niveles, menú de mods, LiveArea y juego en red de
  2 a 4 consolas.
- ⬜ Falta en la Vita: combate de 4, la red entre consolas reales, una hora seguida de juego y oír el sonido.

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

Aún no hay versión descargable: hay que compilarlo con tu copia. Los datos van así:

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

**De 2 a 4 consolas:** todas en la misma red Wi-Fi, con la misma compilación. En MODS, elegid el mismo número de Vitas en todas.

### Compilar

Necesitas Windows con MSYS2 (UCRT64: gcc, binutils, cmake, ninja, SDL2 y vorbis), Python 3 con numpy y VitaSDK en `C:/vitasdk`.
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

**Version 0.1.0-alpha** · Title ID `FIGH00001` · Work in progress.

- ✅ Seen on a real Vita (444/222 MHz): title screen at 60, 3-fighter match at 58.5–59.6 steps per second with dips to 54.
- 🖥️ Seen only on Vita3K or PC: survival, tutorial, shop, crane game, level editor, mods menu, LiveArea and 2–4 console network play.
- ⬜ Not yet tested on a real Vita: 4-fighter matches, network play and long sessions.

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

**Build and install:** there is no download yet; follow the commands in [Compilar](#compilar). The full process has not been tested on a
clean PC.

# Fighties PSVITA

**ULTRA IA VIBECODED!**

[Español](#español) · [English](#english)

![Mapa de controles de PS Vita / PS Vita control map](docs/controls.png)

## Español

Port nativo de **Fighties** para PS Vita: un motor propio en C++ con vitaGL, no un emulador. Los datos y la lógica del juego salen
de **tu copia legal**; aquí no hay nada del juego.

**Versión 0.3.0-alpha** · Title ID `FIGH00001` · Estado: alfa, en desarrollo.

- ✅ Visto en la Vita (444/222 MHz, con botones automáticos): título a 60, combate de 3 a unos 58,5 FPS de media con bajadas a 54, y
  el modo ONLINE del juego entre dos consolas por Wi-Fi local (casi siempre a 60, con bajadas a 46 en la que se une).
- ✅ El VPK que hace el convertidor (mismo motor desde la 0.2.0), en la Vita: dos combates de 3, con 59,7 y 58,4 FPS de media; en el segundo, unos segundos a 47-56.
- ✅ El VPK que se prepara solo, en la Vita: 285 s desde cero, segundo arranque directo y combate de 3 a 58,7 FPS de media.
- 🖥️ Visto solo en Vita3K o PC: supervivencia, tutorial, tienda, grúa, editor de niveles, LiveArea y partidas de 3 y 4.
- ⬜ Sin probar en la Vita con esta versión: online, todos los modos, una hora seguida de juego, oír el sonido y una partida en línea completa.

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

En [Releases](https://github.com/Botarguirix/FightiesVita/releases) hay dos formas. Las dos usan la edición de **Mac** de tu copia de Steam
(tabla de arriba) y ninguna descarga ni envía nada.

**A. El VPK que se prepara solo en la Vita** (`FightiesVita-0.3.0-alpha.vpk`, sin nada del juego):

1. Instálalo con VitaShell.
2. Copia tu carpeta `Fighties.app` dentro de `ux0:data/fighties/`.
3. Abre el juego. La primera vez se prepara solo (unos 5 minutos en una PCH-1000); las siguientes abre directo. Después puedes borrar
   `ux0:data/fighties/Fighties.app`.

Sale sin icono ni LiveArea propios. Al instalar una versión nueva se vuelve a preparar.

**B. En el PC** (`FightiesConversor.exe`, menos de un minuto):

1. Arrastra la carpeta `Fighties.app` encima del programa. No está firmado: si Windows avisa, «Más información» y «Ejecutar de todas formas».
2. Se crea la carpeta `Fighties para la Vita`. Copia su carpeta `data` a `ux0:` e instala su `FightiesVita.vpk` con VitaShell.

Con esta puedes poner **tu icono y LiveArea**: antes de arrastrar, crea junto al programa una carpeta `imagenes` con `icon0`, `pic0`, `bg` y
`startup` (PNG o JPG; `bg` y `startup` van juntas).

**Qué lleva el juego preparado (A o B):** el motor, la lógica traducida de tu copia y las letras libres. No lleva las dos aceleraciones
privadas del autor. Es **solo para ti: no lo compartas**. Al actualizar, no borres `ux0:data/fighties/save`: ahí están tus partidas.

Cómo funciona: [docs/CONVERTIDOR.md](docs/CONVERTIDOR.md).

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

Lo normal es usar `FightiesConversor.exe`. Para compilar todo a mano, necesitas Windows con MSYS2 (UCRT64: gcc, binutils, cmake, ninja, SDL2 y vorbis), Python 3 con numpy y VitaSDK en `C:/vitasdk`.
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

**Version 0.3.0-alpha** · Title ID `FIGH00001` · Alpha, in development.

- ✅ Seen on a real Vita (444/222 MHz, scripted input): title at 60, 3-fighter match averaging about 58.5 FPS with dips to 54, and the
  game's own ONLINE mode between two consoles over local Wi-Fi (mostly 60, dips to 46 on the joining console).
- ✅ Self-converting VPK on a real Vita: 285 s from scratch, direct second start, 3-fighter match averaging 58.7 FPS.
- 🖥️ Seen only on Vita3K or PC: survival, tutorial, shop, crane game, level editor, LiveArea and 3–4 player matches.
- ✅ The VPK built by the converter, on a real Vita: two 3-fighter matches averaging 59.7 and 58.4 FPS (a few seconds at 47–56 in the second).
- ⬜ Not tested on a real Vita with this version: online, every mode, long sessions, sound by ear, a full online match to the end.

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

**Install:** [Releases](https://github.com/Botarguirix/FightiesVita/releases) offers two ways. Both use the **Mac** edition of your own Steam
copy and neither downloads or sends anything.

- **A. Self-converting VPK** (`FightiesVita-0.3.0-alpha.vpk`, no game content): install it with VitaShell, copy your `Fighties.app` folder
  into `ux0:data/fighties/` and launch. The first run prepares everything (about 5 minutes on a PCH-1000); later runs start directly.
  No custom icon or LiveArea. Installing a new version converts again.
- **B. On the PC** (`FightiesConversor.exe`): drop `Fighties.app` on it, copy the resulting `data` folder into `ux0:` and install the VPK.

The prepared game contains your translated game logic: **personal use only**. When updating, keep `ux0:data/fighties/save`.

**Your own icon and LiveArea (optional):** put an `imagenes` folder next to the program with `icon0`, `pic0`, `bg` and `startup` (PNG or
JPG; `bg` and `startup` go together). The converter states what your VPK contains: engine, the logic translated from your copy and free
fonts, without the author's two private speed-ups.

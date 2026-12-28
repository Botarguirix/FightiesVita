# Fighties PS Vita: ROADMAP

Actualizado: 27-12-2026. Versión 0.1.0-alpha. Para seguir: [CHECKPOINT.md](CHECKPOINT.md). **Estado: repasado en Vita3K; en la Vita, título y combate de 3 a 60, con bajadas a 54. ONLINE del propio juego entre dos Vitas y sonido por debajo de 1 ms, vistos el 27-12. Faltan el combate de 4, todos los modos y la sesión de 60 minutos.**

Leyenda: ✅ visto en la Vita · 🖥️ solo en PC (incluye Vita3K) · ⬜ pendiente · ⚠️ estimación sin medir

## Copia del juego
| Dato | Valor |
|---|---|
| Steam | App 362810, depot de Windows 362811, manifiesto 2390610685139602761 |
| Versión / build | 1.0.0.26 / 1033497 (la pública actual) |
| `Fighties.exe` SHA-256 | `36b6fe049b9ab3647662456a3ec5cc42ab4293888cf6a800e8838f48a6cee1db` |
| `steam_api.dll` SHA-256 | `3648e216ecf0c6a474b07e79d39394911bfb9b5c85a52c20886aec1e9709f82d` (firma de Valve válida) |
| `steambridge.dll` SHA-256 | `1e5c3289210d538e4ac09ebad733e7753ed51f9f2753fe41884bf0b3f2d16dbd` |
| `D3DX9_43.dll` SHA-256 | `0b28546be22c71834501f7d7185ede5d79742457331c7ee09efc14490dd64f5f` |

## Lo medido (🖥️)
| Tema | Dato |
|---|---|
| Motor | GameMaker Studio 1.4.1657, lógica compilada (YYC): sin bytecode |
| Contenido | 1 sala a 60 pasos/s, 130 objetos, 1062 scripts, 4083 sprites, 19 547 recortes, 8 shaders, 1 fuente |
| Texturas | 31 páginas: 488 MiB sin comprimir, 122 MiB en DXT5; 118,7 MiB en DXT5 si se recorta y reordena |
| Personaje más pesado | «snow»: ~6,7 MiB con un color; la mayoría, menos de 1 MiB |
| Audio | 13 músicas OGG mono de 44,1 kHz a 80 kbps y 87 efectos WAV (8,7 MiB en total) |
| Código de Windows | 15,4 MB, **cifrado por la protección de Steam**: no se usa |

## Ruta aprobada
Motor propio en C++ (partiendo de una copia del de Momodora) con vitaGL, y la lógica del juego traducida desde la
**edición oficial de Mac** (depot 362812, manifiesto 414440804964233834: descarga 26,3 MB, instalado 64,0 MB).
Existe también Linux (362813, manifiesto 3220646162881039128: descarga 41,3 MB), por si la de Mac no sirve.

**Comprobado el 24-12-2026:** la edición de Mac no está protegida y conserva todos los nombres.

| Dato de Mac | Valor |
|---|---|
| `Fighties` (i386) SHA-256 | `11ca15ba82d5f3f7b85edc546dc0ed8fdda96c6614dc2f220bcfa8625fb2a37f` |
| Datos | `game.ios`, distintos de los de Windows: la lógica de Mac se usa **siempre con los datos de Mac** |
| Lógica | 12,7 MB; 2,8 MB son solo del juego en línea |
| Variables | 2215 por objeto en pantalla (35 KB cada uno) y 28 globales: hay que compactarlas para la Vita |

## Fases
### 0 · Viabilidad
- 🖥️ Copia comprobada, motor y recursos medidos
- 🖥️ Ruta y 60 FPS aprobados
- 🖥️ Edición de Mac descargada: sin protección y con nombres
- 🖥️ Lógica medida: 59 funciones directas del motor y 140 por nombre

### 1 · En el PC
- 🖥️ Datos convertidos y lógica traducida: 2364 funciones, ninguna pendiente
- 🖥️ Logo, portada, menú principal, opciones de versus y arcade, selección de personaje, tutorial
- 🖥️ Combate de arcade completo contra la máquina (3 vidas) hasta la pantalla de resultados, sin fallos en 9000 fotogramas
- 🖥️ Imagen a 960×540 (la mitad exacta de la original), centrada en los 960×544 de la Vita
- 🖥️ Memoria de los objetos: 1,2 MB (antes de compactarla, unos 110 MB)
- 🖥️ Versus de 4 (uno mismo y tres rivales de la máquina): selección, escenario y combate. Rodar añade un rival
- ⬜ Comparación con el juego original, imagen a imagen
- ✅ Texturas compactadas con `tools/compactar_tex.py` (transparencia de sí/no; las 60 zonas con transparencia suave, intactas en una lámina aparte)

### 2 · Completo en Vita3K (carpeta propia `build/vita3k/`)
- 🖥️ Primer VPK (0.1.0, 13,8 MB) instalado: `tools/mixta/compilar_vita.sh`, `ninja -C build/vita`, `tools/vita3k.sh`
- 🖥️ Logo, menú principal, arcade, selección de personaje y combate, con los botones de la Vita
- 🖥️ Memoria en Vita3K: 34 MB de programa, 47 MB de datos y hasta 55 MB de texturas (dos personajes). Falta medir en la consola
- 🖥️ Paradas de carga: acceso a variables, copia de valores y `string_char_at` acelerados (en PC, montar el escenario baja de 78 a 30 ms;
  huella del estado idéntica en 144 puntos, `tools/comparar.sh`). En Vita3K, primera vez → repetido en la misma partida: escenario
  2,17 → 0,36 s; selección de personaje 0,33 → 0,03 s; inicio del combate 0,78 → 0,04 s. La primera vez la causa Vita3K al traducir el programa
- ⬜ Medir en la consola la parada al montar el escenario (0,36 s en Vita3K) y decidir si hay que repartirla
- ⬜ 60 FPS sostenidos: en combate, 45–61 en Vita3K (no vale como medida de la consola)
- 🖥️ Memoria estable en la pantalla de resultados (PC: 182 KB en los fotogramas 3600 y 9000; antes subía)
- 🖥️ Arreglado: con una partida guardada la portada no respondía al mando (opción «joystickon» del juego; ahora va siempre a mando)
- 🖥️ En PC: combates de 4 en los 10 escenarios, sin fallos
- 🖥️ En Vita3K, con partida desbloqueada: tienda (compra de traje), grúa y entrada al editor de niveles
- 🖥️ Vita3K (24-12): supervivencia arranca y el personaje se mueve; el tutorial arranca; un nivel guardado en el editor aparece en la primera casilla de la fila de abajo y se juega contra la máquina
- 🖥️ Sonido en Vita3K: hay señal en el combate y mezclar cuesta 0,4-0,6 ms por frame (objetivo < 1 ms). Falta oírlo
- 🖥️ La «pulsación perdida» de la selección era falsa alarma: eran las pantallas de reglas y «Offline» que van antes
- 🖥️ El aviso de memoria de vídeo casi agotada era falso: ahora solo salta si falla una textura o hay recargas con menos de 58 FPS
- 🖥️ Editor de niveles en Vita3K: poner (un dedo), borrar (dos dedos), guardar y jugar el nivel guardado
- 🖥️ La mitad baja del lienzo del editor mal dibujada es del motor gráfico OpenGL de Vita3K: con Vulkan sale bien, pero el combate baja a unos 7 FPS, así que Vita3K se queda en OpenGL
- 🖥️ Menús: opciones (se guardan al volver al menú principal), borrar partida, ítems, pausa y salir
- 🖥️ En PC: un combate con cada uno de los 32 personajes (golpes y especiales) sin fallos (`tools/personajes.sh`); 10 escenarios
- 🖥️ Arcade, versus contra la máquina, supervivencia, tutorial (solo el inicio), tienda, grúa y editor de niveles
- 🖥️ Guardado y mandos; sonido con señal (falta oírlo en la consola)
- 🖥️ (25-12) **Arreglado: cierre al arrancar, 1 de cada ~10 veces.** Las 32 láminas se subían en un solo fotograma y sus copias temporales llegaban a 104-123 MB. Ahora ~8 MB por fotograma: pico de 46,3 MB
- 🖥️ (25-12) Abrir archivos desde dos hilos, protegido (la biblioteca de la Vita no lo hace)
- 🖥️ (25-12) Tutorial completo (8 páginas), opciones conservadas tras reiniciar, supervivencia con cambio de escenario
- 🖥️ (25-12) LiveArea e icono con las imágenes del usuario (`tools/make_livearea_personal.py`), dentro del VPK. Vista solo en un montaje: ⬜ en la Vita
- 🖥️ (25-12) Versión `work/vsvita_final.vpk`: más de 50 arranques en Vita3K sin cierres; una hora de juego equivalente en PC (4 × 15 min con botones al azar), sin fallos y con la memoria estable
- 🖥️ (25-12) En Vita3K, con esa versión: nivel propio, supervivencia, tutorial y combate de 3 hasta resultados. Pico del heap 48,2 MB; sonido 0,4-1,0 ms por frame, con bloques sueltos de hasta 9 ms
- Repaso con 4 copias a la vez: `tools/recorrido_v3k.py`. La grúa no escribe las monedas con 5 cifras o más: ⬜ comparar con el original

### 3 · En la Vita
- ✅ (25-12, Vita 73) Arranca, se ven bien selección de personaje, escenario, combate de 3 y resultados (menús manejados con guion automático)
- ✅ (25-12) Medido a 444 MHz: heap 47-70 MB y texturas hasta 94 MB; núcleo 0 al 90-99 %, los demás 1-21 %
- ✅ (25-12, Vita 79, 444/222 MHz) Mismo combate, versión a versión. Corrección: el tiempo se iba sobre todo en nuestro motor, no en el código traducido

  | Versión | Pelea (pasos/s) | Lógica / dibujo (ms) | Qué cambia |
  |---|---|---|---|
  | primera | 24,6 | 17,2 / 22,7 | — |
  | motor_Os | 39,1 | 10,2 / 14,4 | accesos a variables directos |
  | directo | 42,2 | 10,1 / 12,3 | dibujos sueltos y llamadas frecuentes sin rodeos; azulejo del título en una pieza |
  | dormir | 45,3 | 8,6 / 12,0 | las ~4400 instancias que solo guardan datos no se recorren |
  | compacto | **50,7** | 8,8 / 9,5 | láminas a la mitad de memoria: caben todas, 0 recargas y sin tirones en la pelea (peor dibujo 15 ms; antes 169) |
  | pgomotor | 49,6 (pelea distinta y más cargada) | 7,6 / 10,2 | motor compilado con lo aprendido de una pelea |
  | **todo2** (instalada) | **58,5** (combate A) y **59,6** (combate B) | 6,4 / 7,2 y 5,2 / 5,9 | bloques fijos del escenario pintados directos; todos los segundos apuntados |

  ⚠️ Hasta `pgotodo` el registro solo apuntaba los segundos por debajo de 58, así que las medias de «compacto» y «pgomotor» son peores que la realidad. Desde `todo2` se apuntan todos cuando hay guion
- ✅ Combates de 3 (dos escenarios, 24 y 40 s) a 60 pasos/s y 444 MHz; el A baja a 54 en sus dos últimos segundos. Núcleo 0 hasta el 94 %, los demás por debajo del 21 %. 10 imágenes y 200 huellas idénticas en PC
- Compilar la lógica con perfil no aporta nada medible; pintar los bloques directos, sí
- ✅ Audio: 0,49-0,85 ms por frame en la 73 (27-12; antes 0,8-0,9 con momentos de 3,2)
- Rehacer el perfil: `tools/archivos_calientes.py`, `tools/pgo_lib.sh gen`, `-DVS_PGO=gen` en `build/vita_pgo`, jugar un guion en Vita3K, `tools/une_perfil.py`, y lo mismo con `usa`
- Medidas comparables: `0 semilla 7` en `guion.txt` fija el azar
- ✅ Título a 60 pasos/s (dibujo 1,6 ms; antes 8,9)
- ⬜ [CPU-bound] Combate de 4 y momentos con muchos efectos: sin medir; margen de 1-3 ms
- ⬜ [CPU-bound] Montar el escenario congela ~0,65 s (dentro de una pantalla de carga: decidir si importa)
- ✅ Memoria de vídeo con las láminas compactadas: 65 MB en 32 láminas; libres 13 MB de VRAM, 23 de RAM y 26 de phycont (Vita 79)
- ⬜ Audio: falta oírlo
- ⬜ Combate de 4 a la velocidad elegida, sin caídas
- ⬜ Todos los modos y sesión de 60 minutos
- 🖥️ Menú MODS (SELECT + L + R) con el estilo del juego: Wi-Fi, rendimiento, letra y tamaño. ✅ (25-12, Vitas 73 y 76) Se abre y empareja las dos consolas

### 4 · Después del juego individual
- 🖥️ Varios jugadores en red local, de 2 a 4, una consola por jugador. Se elige en MODS; el juego se reabre y las busca. Cuatro Vita3K: combate igual en todos (huellas y 0 píxeles distintos) y emparejamiento desde el menú con botones. Detalle: `_VitaComun/conocimiento/27_JUGAR_EN_RED_LOCAL.md`
- ✅ (25-12, Vitas 73 y 76, 444/222 MHz, mandos con guion automático) Dos consolas por Wi-Fi: se encuentran solas desde MODS y juegan un combate de 2 con huellas iguales y 0 píxeles distintos en 5 fotos. 59 pasos/s de media. Baja a 35-38 en el segundo en que se monta el escenario. Núcleo 0 al 50-65 %, los demás por debajo del 20 %; heap 59 MB; audio 0,7-2,3 ms por frame (objetivo < 1)
- ✅ (25-12) Palanca desviada: la izquierda de la 76 marca 87 en reposo y movía sola el cursor. El port aprende el reposo de cada palanca. Versión `work/vsvita_red3.vpk`, instalada en la 73 y la 76
- 🖥️ (27-12) **Modo ONLINE del propio juego** (VERSUS y SURVIVAL > ONLINE > CREATE / JOIN) por Wi-Fi local, sin MODS y sin reabrir. `runner/src/lobby.cpp` hace de Steam; el anfitrión simula y manda el estado. PC: combates de 2, 3 y 4 con todos moviéndose, 5 % de pérdida, SURVIVAL de 2, y salida del anfitrión (aviso y vuelta al menú). Vita3K: combates de 2 y 4
  - Vita3K, dos copias, combate: 55-61 FPS en la primera prueba y 44-62 en la última, con otra carga del PC sin medir; heap 49 MB, audio 0,27-0,34 ms por frame. Con cuatro copias el PC se satura y los FPS no valen
  - Envíos agrupados por paso: con 3 jugadores en PC, de 14 envíos por paso a unos 160 por segundo
  - ✅ (27-12, Vitas 73 y 79, 444/222 MHz, mandos con guion automático) Se encuentran solas, la lista muestra el nombre de la consola y juegan dos combates de VERSUS. En el largo (~105 s de pelea): anfitrión 59-61 FPS (lógica 6 ms, dibujo 5 ms, núcleo 0 al 72 %); invitado casi siempre 60, con dos segundos a 46 (dibujo 10 ms, picos de 17; núcleo 0 al 79 %). Demás núcleos < 25 %, heap 59 MB, audio 0,49-0,82 ms por frame. Imagen casi igual en las dos. Las fotos de la prueba bajan los FPS: no contarlas
  - ⬜ [CPU-bound] El dibujo del invitado cuesta el doble que el del anfitrión: ver qué hace al leer los mensajes
  - ⬜ En la Vita: aviso sin Wi-Fi y SURVIVAL en línea. ⬜ Fin de un combate completo y revancha. ⬜ Decidir si se quita el Wi-Fi de MODS
  - Pruebas: `tools/sala_pc.py` y `tools/sala_v3k.py`
- ⬜ Red con 3 y 4 Vitas, y partida con personas a los mandos
- ✅ (25-12, Vitas 73 y 76) Dos VPK del mismo programa (`tools/dos_vpk.py`): **manual** (`work/fighties_manual.vpk`, icono «Fighties»), sin nada automático, y **pruebas** (`work/fighties_pruebas.vpk`, icono «Fighties Pruebas», FIGH00002), que admite guiones. Los dos usan los mismos datos. Instalados en la 73, la 76 y la 79; el manual abre a 60 y no se mueve solo. El de pruebas, 🖥️ Vita3K
- 🖥️ (27-12) Sonido a la mitad de coste: la música se lee entera a memoria en el hilo cargador (≤ 1,3 MB) y se mezcla por bloques. Mismo combate en Vita3K, a partir del primer tramo: 0,44-1,00 → 0,28-0,42 ms por frame. Resultado idéntico byte a byte (`tools/prueba_audio.sh`). El primer tramo tras arrancar aún tiene un parón largo en Vita3K, antes y después del cambio. ✅ (27-12, Vita 73, 444/222 MHz) Mismo combate de 3: de 0,75-3,22 a 0,49-0,85 ms por frame (objetivo < 1, cumplido); pelea a 58,5 FPS de media, heap 59 MB. ⬜ Oírlo
- ⬜ `tools/red_mixta.py` (Vitas y copias de PC en una partida): aún no ha conseguido juntar a los cuatro. Usarlo solo con el VPK de pruebas
- 🖥️ (27-12) Conversor para PC en un paso (`tools/convertir_datos.py RUTA/Fighties.app SALIDA`): desde una copia limpia del repositorio da los mismos datos que usa la consola (170 archivos, solo cambia el texto de una marca). La lógica generada también es la misma, sin los tres atajos privados
- 🖥️ (27-12) VPK compilado entero desde una copia limpia, siguiendo los pasos del README: en Vita3K arranca y juega un combate de 3 a ~60 FPS; heap 49 MB, audio 0,23-0,33 ms por frame. Prueba cortada a los 100 s, sin llegar a los resultados
- 🖥️ (27-12) Convertidor de doble clic (`CONVERTIR.bat`) y paquete público con lista cerrada (`tools/haz_publico.py`)
- ⬜ (en curso, aprobado el 27-12) Convertidor sin instalar nada, como el de Rivals (`RivalsVita/tools/directo`): traductor directo de x86 a ARM. 🖥️ Hecho: calcula lo mismo en dos partidas de 4.000 fotogramas (`tools/directo/banco.sh`), programa de 7,7 MB en vez de 13,9 y, en Vita3K, combate de 3 a 58-59 FPS (lógica 4,4-5,2 ms; la actual, 5,8-6,4). ✅ En la Vita 73 (28-12, 444/222 MHz), combate de 4 idéntico foto a foto: combate A 59,8 FPS contra 59,3 de la actual (1 s por debajo de 58 contra 5 s; lógica 6,9 ms contra 8,7); combate B 59,3 contra 55,0 (1 s contra 15 s; lógica 9,2 contra 11,8). El tirón suelto a 48-51 FPS del fotograma 4000 lo causaba la foto de la prueba, no el juego. Audio 0,56-0,67 ms; faltan online, los demás modos y sesión larga. 🖥️ Programa de Windows en un solo archivo hecho (28-12): 3,8 MB, segundos en vez de más de una hora, sin instalar nada; datos idénticos a los de antes ([CONVERTIDOR.md](CONVERTIDOR.md)). ✅ Su VPK en la Vita 73 (28-12, 444/222 MHz, sin los atajos privados), dos combates de 3: 59,7 y 58,4 FPS de media; lógica 5,8 y 6,1 ms; heap 59 MB; audio 0,74-0,82 ms. En el segundo, 8 s a 47-56 FPS por el dibujo (11-13,5 ms) [CPU-bound]: pendiente. No comparable uno a uno con las medidas anteriores (otros personajes). Falta el que se convierte solo
- ⬜ Decidir la licencia

## Cambios respecto al original
- Láminas DXT1: en el PC cambia menos del 0,6 % de los puntos de la imagen y no se aprecia a simple vista. Para volver: `tex/` y `game.vsd` de `work/datos/vsdata`.
- Un paso de más de 15,5 ms hace que el siguiente no se dibuje (nunca dos seguidos): el juego mantiene su velocidad.

## Decisiones pendientes
1. Relojes a 500 MHz en la consola (los sube el usuario); las medidas del 25-12 son a 444.

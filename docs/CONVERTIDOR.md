# Convertidor de un solo archivo

`FightiesConversor.exe` hace el VPK y los datos desde la copia de Mac de cada persona, sin instalar nada. Tarda segundos.

## Qué lleva dentro
Imágenes propias opcionales: carpeta `imagenes` junto al programa o `--imagenes CARPETA` (`icon0` 128x128, `pic0` 960x544, `bg` 840x500,
`startup` 280x158); el programa las pasa a PNG de 8 bits (`imagenes.cpp`).

El motor ya compilado, con un **hueco vacío** donde va la lógica del juego, y las letras libres. Nada del juego. Los atajos privados tampoco van.

## Qué hace
1. Comprueba las huellas de `Fighties` y `game.ios`.
2. Prepara los datos: los mismos octetos que `tools/convertir_datos.py`.
3. Lee los símbolos del ejecutable de Mac, traduce la lógica (`tools/directo`) y rellena el hueco.
4. Comprueba la huella del resultado y crea el VPK.

Distribución del hueco: marca | saltos al motor | código | tabla de funciones (`tools/conversor/plantilla.py`, `logica.cpp`).

## Cómo se hace el programa
```bash
bash tools/conversor/motor.sh                       # motor con hueco (PERFIL=carpeta para usar un perfil)
JUEGO=RUTA/Fighties.app bash tools/conversor/haz.sh  # build/conversor/FightiesConversor.exe
```
`haz.sh` convierte una vez para saber la huella que debe salir y la guarda en el programa. Si cambia el tamaño del código, cambian los
dos números de `plantilla.py` en ambos guiones; si no cabe, el programa lo dice y para.

## VPK que se convierte solo en la Vita (0.3.0)

`tools/autoconv`: `eboot.bin` es un programa pequeño y `motor.bin` el motor con el hueco vacío. La persona copia `Fighties.app` (edición de Mac)
en `ux0:data/fighties/`. La primera vez comprueba los SHA-256, prepara los datos, traduce, rellena el hueco, comprueba la huella y deja
`juego.bin` en la carpeta de la app (antes hay que hacer `sceAppMgrUmount("app0:")`); después solo abre `juego.bin`. No lleva nada del juego.

```
bash tools/conversor/motor.sh && bash tools/conversor/haz.sh && bash tools/autoconv/haz.sh   # build/autoconv/FightiesVita-0.3.0-alpha.vpk
```

🖥️ Vita3K: 96 s, 170 archivos de datos y `juego.bin` idénticos a los del PC, el juego a 60 y el segundo arranque directo.

✅ Vita 73 (28-12, 444/222 MHz): convirtió desde cero en 285 s, `game.vsd`, `ext.tsv` y la huella de `juego.bin` iguales a los del PC, menú y combate
correctos (58,7 FPS de media, bajadas a 52; audio 0,8 ms; heap del juego 59 MB) y el segundo arranque directo. Pide 200 MB de heap con
`ATTRIBUTE2=12` (pico visto 141 MB).

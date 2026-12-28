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

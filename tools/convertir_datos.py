"""Prepara en el PC los datos del juego para la Vita desde TU copia de la edicion de Mac (Fighties.app, de Steam). Un solo paso.
Uso: py -3 tools/convertir_datos.py RUTA/Fighties.app SALIDA      -> SALIDA/fighties, que se copia entera a ux0:data/
Necesita build/pc (vsconv.exe y lz4comp.dll; ver README), numpy y las DLL de MSYS2 UCRT64. Lo generado deriva del juego: solo uso personal, no se comparte."""
import ctypes, glob, hashlib, os, shutil, subprocess, sys, tempfile

AQUI = os.path.dirname(os.path.abspath(__file__)); RAIZ = os.path.dirname(AQUI)
HASH = {"MacOS/Fighties": "11ca15ba82d5f3f7b85edc546dc0ed8fdda96c6614dc2f220bcfa8625fb2a37f",
        "Resources/game.ios": "889a842e1ff5807dc537fa1560acf890c24dc9045c79cbc18363af526561067c"}
if len(sys.argv) != 3: sys.exit(__doc__)
app = os.path.join(sys.argv[1], "Contents") if os.path.isdir(os.path.join(sys.argv[1], "Contents")) else sys.argv[1]
sal = os.path.join(os.path.abspath(sys.argv[2]), "fighties")
for f, h in HASH.items():
    p = os.path.join(app, f)
    if not os.path.isfile(p): sys.exit("No esta " + p)
    if hashlib.sha256(open(p, "rb").read()).hexdigest() != h: sys.exit(f + ": no es la version soportada (ver README)")
if os.path.exists(sal): sys.exit("Ya existe " + sal + ": elige otra carpeta de salida")
vsconv = os.path.join(RAIZ, "build", "pc", "vsconv.exe")
if not os.path.isfile(vsconv): sys.exit("Falta " + vsconv + " (compilar antes la parte de PC)")
entorno = dict(os.environ, PATH=r"C:\msys64\ucrt64\bin;" + os.environ["PATH"])


def paso(nombre, *a):
    print("==", nombre, flush=True)
    r = subprocess.run([str(x) for x in a], env=entorno, cwd=RAIZ, capture_output=True, text=True, errors="replace")
    if r.returncode: sys.exit(nombre + " ha fallado:\n" + (r.stdout + r.stderr)[-1500:])


ios = os.path.join(app, "Resources", "game.ios"); py = sys.executable
with tempfile.TemporaryDirectory(prefix="fighties_") as t:
    todo = os.path.join(t, "todo")
    paso("texturas, sonidos y datos", vsconv, "all", ios, os.path.join(app, "Resources"), todo)
    vsd = os.path.dirname(next(iter(glob.glob(todo + "/**/game.vsd", recursive=True)), "")) or sys.exit("vsconv no ha dejado game.vsd")
    paso("recorridos", py, "-I", os.path.join(AQUI, "mixta", "exportar_paths.py"), ios, vsd)
    paso("efectos de imagen", py, "-I", os.path.join(AQUI, "mixta", "exportar_shaders.py"), ios, vsd)
    paso("extensiones", py, "-I", os.path.join(AQUI, "mixta", "extensiones.py"), ios, os.path.join(vsd, "ext.tsv"))
    paso("compactar texturas", py, os.path.join(AQUI, "compactar_tex.py"), vsd, os.path.join(sal, "vsdata"))
os.makedirs(os.path.join(sal, "game"))
for f in glob.glob(os.path.join(app, "Resources", "*.ogg")): shutil.copy2(f, os.path.join(sal, "game"))
shutil.copy2(os.path.join(app, "MacOS", "Fighties"), sal)
n = sum(len(x[2]) for x in os.walk(sal)); print(f"Listo: {n} archivos en {sal}. Copia esa carpeta a ux0:data/ de la Vita.")

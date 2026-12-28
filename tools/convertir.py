"""Genera el VPK de Fighties para PS Vita y sus datos desde TU copia de la edicion de Mac (Steam, depot 362812). No descarga nada,
no instala nada y no modifica la carpeta del juego. Resultado en work/para_la_vita/.
Uso: CONVERTIR.bat [RUTA/Fighties.app] [--hilos N]     (si se corta, se vuelve a abrir y sigue)
El VPK que sale lleva la logica del juego traducida: es solo para ti, no se comparte."""
import argparse, glob, hashlib, os, shutil, subprocess, sys, time, zipfile

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); T = os.path.join(RAIZ, "tools")
MSYS, SDK, SAL = r"C:\msys64", r"C:\vitasdk", os.path.join(RAIZ, "work", "para_la_vita")
VERSION = "0.1.0-alpha"
HASH = {"MacOS/Fighties": "11ca15ba82d5f3f7b85edc546dc0ed8fdda96c6614dc2f220bcfa8625fb2a37f",
        "Resources/game.ios": "889a842e1ff5807dc537fa1560acf890c24dc9045c79cbc18363af526561067c"}
ENT = dict(os.environ, VITASDK="C:/vitasdk", PYTHONUTF8="1",
           PATH=os.pathsep.join([SDK + r"\bin", MSYS + r"\ucrt64\bin", MSYS + r"\usr\bin", os.environ["PATH"]]))


def sha(f):
    with open(f, "rb") as h: return hashlib.sha256(h.read()).hexdigest()


def paso(nombre, *a):
    print("==", nombre, flush=True); t = time.time()
    a = [shutil.which(str(a[0]), path=ENT["PATH"]) or str(a[0]), *map(str, a[1:])]   # Windows busca el programa en el PATH de este proceso, no en el de env
    if subprocess.run(a, env=ENT, cwd=RAIZ).returncode: sys.exit("ERROR en: " + nombre)
    print(f"   hecho en {time.time() - t:.0f} s", flush=True)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("app", nargs="?"); a.add_argument("--hilos", type=int, default=max(1, min(8, (os.cpu_count() or 4) // 2)))
    o = a.parse_args(); py = sys.executable
    falta = [n for n, p in {
        "MSYS2 en C:\\msys64": MSYS + r"\usr\bin\bash.exe", "gcc (MSYS2 UCRT64)": MSYS + r"\ucrt64\bin\g++.exe",
        "objdump (MSYS2 UCRT64)": MSYS + r"\ucrt64\bin\objdump.exe", "cmake (MSYS2 UCRT64)": MSYS + r"\ucrt64\bin\cmake.exe",
        "ninja (MSYS2 UCRT64)": MSYS + r"\ucrt64\bin\ninja.exe", "VitaSDK en C:\\vitasdk": SDK + r"\bin\arm-vita-eabi-gcc.exe",
        "vitaGL (vdpm)": SDK + r"\arm-vita-eabi\lib\libvitaGL.a"}.items() if not os.path.isfile(p)]
    if subprocess.run([py, "-c", "import numpy"], capture_output=True).returncode: falta.append("numpy (py -3 -m pip install numpy)")
    if falta: sys.exit("Falta instalar:\n  - " + "\n  - ".join(falta) + "\nVer README, apartado Requisitos.")
    app = (o.app or input("Arrastra aqui la carpeta Fighties.app (edicion de Mac) y pulsa Intro: ")).strip().strip('"')
    app = os.path.abspath(app); cont = os.path.join(app, "Contents")
    for f, h in HASH.items():
        p = os.path.join(cont, f)
        if not os.path.isfile(p): sys.exit(f"No esta {p}\nHace falta la edicion de MAC del juego; la de Windows no sirve.")
        if sha(p) != h: sys.exit(f + ": no es la version admitida (ver README, version de Steam necesaria).")

    paso("herramientas de PC", "cmake", "-S", "runner", "-B", "build/pc", "-G", "Ninja", "-DVS_TOOLS_ONLY=ON")
    paso("compilar herramientas", "ninja", "-C", "build/pc", "-j", o.hilos, "vsconv", "lz4comp")
    # Cada resultado se hace aparte y se le pone el nombre bueno al acabar: si se corta, no queda nada a medias
    datos, tmp = os.path.join(RAIZ, "work", "datos_listos"), os.path.join(RAIZ, "work", "datos_a_medias")
    if not os.path.isdir(datos):
        shutil.rmtree(tmp, ignore_errors=True)
        paso("datos del juego", py, os.path.join(T, "convertir_datos.py"), app, tmp); os.rename(tmp, datos)
    gen, tmp = os.path.join(RAIZ, "work", "mixta", "gen"), os.path.join(RAIZ, "work", "mixta", "gen_a_medias")
    if not os.path.isdir(gen):
        shutil.rmtree(tmp, ignore_errors=True)
        paso("logica del juego", py, os.path.join(T, "mixta", "generar_logica.py"), os.path.join(cont, "MacOS", "Fighties"), tmp); os.rename(tmp, gen)
    lib = os.path.join(RAIZ, "build", "gml_vita", "libmomogml.a")
    paso("compilar la logica (lo mas largo)", MSYS + r"\usr\bin\bash.exe", "tools/mixta/compilar_vita.sh", o.hilos)
    if not os.path.isfile(lib): sys.exit("ERROR: no se ha creado " + lib)
    paso("preparar el VPK", "cmake", "-S", "runner", "-B", "build/vita", "-G", "Ninja",
         "-DCMAKE_TOOLCHAIN_FILE=C:/vitasdk/share/vita.toolchain.cmake", "-DMOMO_GML_PREBUILT=" + lib.replace("\\", "/"))
    paso("compilar el VPK", "ninja", "-C", "build/vita", "-j", o.hilos)

    vpk = os.path.join(RAIZ, "build", "vita", "vsvita.vpk")
    with zipfile.ZipFile(vpk) as z:
        if z.testzip() or "eboot.bin" not in z.namelist(): sys.exit("ERROR: el VPK no esta bien")
    shutil.rmtree(SAL, ignore_errors=True); os.makedirs(SAL)
    dst = os.path.join(SAL, f"FightiesVita-{VERSION}-personal.vpk"); shutil.copy2(vpk, dst)
    shutil.copytree(os.path.join(datos, "fighties"), os.path.join(SAL, "ux0_data", "fighties"))
    print(f"\nLISTO: {SAL}\n 1. Copia la carpeta ux0_data\\fighties a ux0:data/ de la Vita.\n 2. Instala {os.path.basename(dst)} con VitaShell."
          f"\nSHA-256 del VPK: {sha(dst)}\nSolo para uso personal: no lo compartas.")


if __name__ == "__main__": main()

"""Hace el zip publico del convertidor (sin nada del juego): build/release/FightiesVita-<version>-convertidor.zip
Solo entran archivos que estan en git, de una lista cerrada de sitios y tipos, y se para si ve algo privado o binario.
Uso: python tools/haz_publico.py"""
import hashlib, os, re, subprocess, sys, zipfile

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); os.chdir(RAIZ)
VERSION = re.search(r'^VERSION = "(.+)"', open("tools/convertir.py", encoding="utf-8").read(), re.M)[1]
SITIOS = [r"README\.md", r"CONVERTIR\.bat", r"docs/controls\.png", r"runner/CMakeLists\.txt", r"runner/ORIGEN\.md",
          r"runner/(src|tools|third_party)/\w+\.(c|cpp|h|inc)", r"runner/vita/fuentes/(\w+\.ttf|LICENCIAS_OFL\.txt)",
          r"runner/vita/sce_sys/livearea/contents/template\.xml",
          r"tools/(convertir|convertir_datos|compactar_tex|alfa_paginas|macdb|xlat)\.py", r"tools/xlrt\.h", r"tools/mixta/\w+\.(py|sh|c|h)"]
PRIVADO = [rb"\b192\.168\.\d+\.\d+", rb"[Cc]:[\\/]+Users[\\/]", rb"/home/[a-z]", rb"ghp_\w{20}", rb"github_pat_", rb"BEGIN [A-Z ]*PRIVATE KEY",
           rb"[\w.+-]+@(gmail|hotmail|outlook|yahoo|live)\.\w+"]
lista = [f for f in subprocess.run(["git", "ls-files"], capture_output=True, text=True, check=True).stdout.split("\n") if f and any(re.fullmatch(p, f) for p in SITIOS)]
for f in ("CONVERTIR.bat", "README.md", "tools/convertir.py", "tools/macdb.py", "runner/CMakeLists.txt"):
    if f not in lista: sys.exit("PARADO: falta en git " + f)
if subprocess.run(["git", "status", "--porcelain", "--", *lista], capture_output=True, text=True).stdout.strip(): sys.exit("PARADO: hay cambios sin guardar en git")
base = f"FightiesVita-{VERSION}-convertidor"; os.makedirs("build/release", exist_ok=True); sal = f"build/release/{base}.zip"
with zipfile.ZipFile(sal, "w", zipfile.ZIP_DEFLATED) as z:
    for f in sorted(lista):
        d = open(f, "rb").read()
        if not f.endswith((".ttf", ".png")) and b"\0" in d: sys.exit("PARADO: binario inesperado " + f)
        if not f.endswith((".ttf", ".png")) and "LICENCIAS_OFL" not in f:   # las licencias llevan el correo publico de sus autores
            for p in PRIVADO:
                if re.search(p, d): sys.exit(f"PARADO: {f} parece llevar algo privado ({p.decode()})")
        i = zipfile.ZipInfo(f"{base}/{f}", (2026, 1, 1, 0, 0, 0)); i.compress_type = zipfile.ZIP_DEFLATED; i.external_attr = 0o644 << 16; z.writestr(i, d)
print(sal, len(lista), "archivos", os.path.getsize(sal), "bytes\nSHA-256", hashlib.sha256(open(sal, "rb").read()).hexdigest())

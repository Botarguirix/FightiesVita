"""Genera en el PC la logica del juego (C) desde TU copia del ejecutable de Mac, con todos los pasos en orden:
macdb.py -> xlall.py -> redis.py -> jtfix.py. Al final quita duplicados y vacia xl_faltan.c (las funciones del motor las pone
runner/src/yyc.cpp).
Uso: python tools/mixta/generar_logica.py EJECUTABLE_MAC [DIR_SALIDA]      (por defecto work/mixta/gen)
Necesita objdump (MSYS2 UCRT64) en el PATH. Lo generado deriva del juego: solo uso personal, no se comparte."""
import glob, hashlib, os, re, subprocess, sys

AQUI = os.path.dirname(os.path.abspath(__file__)); RAIZ = os.path.dirname(os.path.dirname(AQUI))
SHA = "11ca15ba82d5f3f7b85edc546dc0ed8fdda96c6614dc2f220bcfa8625fb2a37f"
exe = sys.argv[1]; gen = sys.argv[2] if len(sys.argv) > 2 else os.path.join(RAIZ, "work", "mixta", "gen")
if hashlib.sha256(open(exe, "rb").read()).hexdigest() != SHA: sys.exit("El ejecutable no es el de la version soportada (ver README)")
if os.path.exists(os.path.join(gen, "xl_decl.h")): sys.exit("Ya hay logica generada en " + gen + ": borra esa carpeta para rehacerla")
os.makedirs(gen, exist_ok=True)
db = os.path.join(gen, "macdb.pickle")


def paso(script, *a):
    print("==", os.path.basename(script), flush=True)
    subprocess.run([sys.executable, script, *a], check=True)


paso(os.path.join(RAIZ, "tools", "macdb.py"), exe, db)
paso(os.path.join(AQUI, "xlall.py"), db, os.path.join(AQUI, "yyc_capa.c"), gen)
paso(os.path.join(AQUI, "redis.py"), db, exe, gen)
paso(os.path.join(AQUI, "jtfix.py"), db, exe, gen)
# redis.py vuelve a traducir alguna funcion que xlall.py ya habia sacado: se queda la de xl_extra.c
extra = re.findall(r"^void F_[0-9a-f]+\(CPU \*c\) \{", open(os.path.join(gen, "xl_extra.c")).read(), re.M)
for fn in glob.glob(os.path.join(gen, "xl_[0-9][0-9][0-9].c")):
    t = orig = open(fn).read()
    for h in extra:
        if h in t:
            i = t.index(h); t = t[:i] + t[t.index("\n}\n", i) + 3:]
    if t != orig: open(fn, "w").write(t)
# accesos a la pila (ebp/esp): sin mirar si son variables de instancia (xlrt_mac.h)
PILA = re.compile(r"\b(LD|ST)(8|16|32|64|128A?)\((?=(?:\(uint32_t\)\()?(?:ebp|esp)\b)")
tiene = set()
for fn in glob.glob(os.path.join(gen, "xl_*.c")):
    t = open(fn).read(); t2 = PILA.sub(r"\1\2S(", t)
    if t2 != t: open(fn, "w").write(t2)
    if "faltan" not in fn: tiene |= set(re.findall(r"^void (F_[0-9a-f]+)\(CPU \*c\) \{", t, re.M))
sin = set(re.findall(r"^void (F_[0-9a-f]+)\(CPU \*c\);", open(os.path.join(gen, "xl_decl.h")).read(), re.M)) - tiene
if sin: sys.exit(f"FALTAN {len(sin)} funciones por traducir: " + " ".join(sorted(sin)))
open(os.path.join(gen, "xl_faltan.c"), "w").write('#include "xl_decl.h"\n')
print("Listo:", gen)

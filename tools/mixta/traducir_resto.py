"""Traduce las funciones gml_* que quedaron sin C (xl_tabla las nombra y ningun xl_*.c las define) -> xl_resto_N.c
Uso: traducir_resto.py DIR_GEN [--ver]   (--ver: solo dice por que fallan)"""
import collections, glob, os, pickle, re, sys
AQUI = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(AQUI, ".."))
import xlat
gen = sys.argv[1]; D = pickle.load(open(os.path.join(gen, "macdb.pickle"), "rb")); F, N, stubs = D["funcs"], D["names"], D["plt"]
isg = lambda a: "gml_" in N.get(a, ""); cname = lambda n: "E" + re.sub(r"[^A-Za-z0-9_]", "_", n)
plt = {a: cname(n) for a, n in stubs.items()}
for a in F:
    if not isg(a): plt[a] = cname(N.get(a, f"x{a:x}"))
xlat.TRAP_IMPORTS = {cname(n) for n in ("__Unwind_Resume", "___clang_call_terminate", "___stack_chk_fail", "___cxa_rethrow", "___cxa_throw", "_abort")}
xlat.NATIVE_IMPORTS = set(plt.values())
prep = lambda ins: [(a, n, "push", f"0x{a + n:x}") if op == "call" and re.match(r"^[0-9a-f]{8}$", x) and int(x, 16) == a + n else (a, n, op, x) for a, n, op, x in ins]
tiene = set()
for fn in glob.glob(os.path.join(gen, "xl_*.c")):
    if "resto" in fn: continue
    tiene |= {int(x, 16) for x in re.findall(r"^void F_([0-9a-f]+)\(CPU \*c\) \{", open(fn).read(), re.M)}
todas = {int(x, 16) for x in re.findall(r"^void F_([0-9a-f]+)\(CPU \*c\);", open(os.path.join(gen, "xl_decl.h")).read(), re.M)}
g = {a: prep(i) for a, i in F.items() if isg(a)}; mal = collections.Counter(); ok = []
for s in sorted(todas - tiene):
    f = xlat.Func(s, g[s], g, plt)
    if f.err: mal[str(f.err)[:150]] += 1; print(f"{s:x}", N[s][:60], str(f.err)[:200])
    else: ok.append(f"/* {N[s]} */\n" + f.emit().replace(f"static void F_{s:x}", f"void F_{s:x}", 1))
print("faltaban", len(todas - tiene), "traducidas", len(ok), "fallan", sum(mal.values()))
if "--ver" not in sys.argv:
    for k in range(0, len(ok), 4): open(os.path.join(gen, f"xl_resto_{k // 4:02d}.c"), "w").write('#include "xl_decl.h"\n' + "\n".join(ok[k:k + 4]) + "\n")

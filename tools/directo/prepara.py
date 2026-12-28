"""Lista de funciones, nativas y tablas de salto para el traductor directo, desde la base de datos de macdb.py + redis.py.
Uso: prepara.py MACDB.pickle MACHO DIR_GEN SALIDA.tsv     (solo direcciones y nombres del motor; deriva del juego: a work/)"""
import os, pickle, re, struct, sys
db, macho, gen, sal = sys.argv[1:5]
D = pickle.load(open(db, "rb")); F, N, stubs = D["funcs"], D["names"], D["plt"]
b = open(macho, "rb").read(); segs = [(va, fo, fs) for va, fo, fs, vs, nm in D["segs"]]
def rd32(a):
    for va, fo, fs in segs:
        if va <= a < va + fs: return struct.unpack_from("<i", b, fo + a - va)[0]
isg = lambda a: "gml_" in N.get(a, "")
cname = lambda n: "E" + re.sub(r"[^A-Za-z0-9_]", "_", n)
TRAP = {cname(n) for n in ("__Unwind_Resume", "___clang_call_terminate", "___stack_chk_fail", "___cxa_rethrow", "___cxa_throw", "_abort")}
tiene = set(re.findall(r"^void IMP_(\w+)\(", open(os.path.join(gen, "xl_decl.h")).read(), re.M))
tx = D["sects"]["__text"]; starts = sorted(F); R = {"eax": 0, "ecx": 1, "edx": 2, "ebx": 3, "esi": 6, "edi": 7}
PAT = re.compile(r"^(e[a-z]{2}),DWORD PTR \[(e[a-z]{2})\+(e[a-z]{2})\*4\+(0x[0-9a-f]+)\]$")
nsw = 0
with open(sal, "w", newline="\n") as f:
    f.write(f"T {tx[0]:x} {tx[0] + tx[1]:x} {tx[2]:x}\n")
    for k, s in enumerate(starts):
        e = starts[k + 1] if k + 1 < len(starts) else tx[0] + tx[1]
        if isg(s): f.write(f"F {s:x} {e:x}\n")
    for a, n in sorted([(a, cname(n)) for a, n in stubs.items()] + [(a, cname(N.get(a, f"x{a:x}"))) for a in F if not isg(a)]):
        if n in TRAP: f.write(f"X {a:x}\n")
        elif n in tiene: f.write(f"N {a:x} {n}\n")
    if len(sys.argv) > 5 and os.path.isfile(sys.argv[5]):   # atajos propios (privados): NAT_x y NATL_x
        for l, a in re.findall(r"\bNAT(L?)_([0-9a-f]+)\(CPU", open(sys.argv[5], encoding="utf-8").read()): f.write(f"{'L' if l else 'A'} {a}\n")
    for k, s in enumerate(starts):   # mismo reconocimiento que jtfix.py
        if not isg(s): continue
        ins = F[s]; end = starts[k + 1] if k + 1 < len(starts) else tx[0] + tx[1]
        pic = next((a + n for i, (a, n, op, x) in enumerate(ins[:-1]) if op == "call" and x == f"{a + n:08x}" and ins[i + 1][2] == "pop"), None)
        addrs = {x[0] for x in ins}
        for i in range(2, len(ins)):
            a, n, op, x = ins[i]
            if op != "jmp" or not re.match(r"^e[a-z]{2}$", x): continue
            m = None
            for j in range(i - 1, max(0, i - 5), -1):
                mm = PAT.match(ins[j][3])
                if mm and mm[1] == x and (ins[j][2] == "mov" or (ins[j][2] == "add" and j == i - 1 and mm[2] == x)): m = mm; break
            if not m or pic is None: print("salto sin reconocer", N[s], hex(a)); continue
            ts = []
            for q in range(4096):
                v = rd32(pic + int(m[4], 16) + 4 * q); t = (pic + v) & 0xffffffff if v is not None else 0
                if t not in addrs or not s <= t < end: break
                ts.append(t)
            if ts: f.write(f"S {ins[j][0]:x} {R[m[3]]} {len(ts)} " + " ".join(f"{t:x}" for t in ts) + "\n"); nsw += 1
print("listo", sal, "tablas", nsw)

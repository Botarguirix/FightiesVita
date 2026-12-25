"""Orden de registro de las integradas con esta version del motor (1.4.1657). Rapido: solo desensambla las 3 funciones que registran.
Uso: refs_yy.py MACHO SALIDA.inc"""
import bisect, os, re, struct, subprocess, sys, tempfile
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import macdb
b, sects, segs, syms, stubs = macdb.macho(sys.argv[1]); t = sects["__text"]; A = sorted(syms); inv = {v: k for k, v in syms.items()}
def cs(a):
    for va, fo, fs, vs, nm in segs:
        if va <= a < va + fs: o = fo + a - va; return b[o:b.index(b"\0", o)].decode("latin1")
add = inv["__Z20Variable_BuiltIn_AddPcPFbP9CInstanceiP6RValueES5_b"]; names = []
def dis(a):
    e = A[bisect.bisect_right(A, a)]; f = tempfile.NamedTemporaryFile(delete=False); f.write(b[t[2]+a-t[0]:t[2]+e-t[0]]); f.close()
    o = subprocess.run(["objdump", "-D", "-b", "binary", "-m", "i386", "-M", "intel", "--no-show-raw-insn", f"--adjust-vma={a:#x}", f.name], capture_output=True, text=True).stdout; os.unlink(f.name)
    return [(int(m[1], 16), m[2], m[3].strip()) for m in re.finditer(r"^\s*([0-9a-f]+):\s+(\S+)[ ]*(.*)$", o, re.M)]
for fn in ("__Z18InitLocalVariablesv", "__Z19InitGlobalVariablesv", "__Z24InitYoYoBuiltInVariablesv"):
    pic, regs, arg0, n0 = {}, {}, None, len(names); ins = dis(inv[fn])
    for i, (a, op, x) in enumerate(ins):
        if op == "call" and i + 1 < len(ins) and x == hex(ins[i+1][0]) and ins[i+1][1] == "pop": pic[ins[i+1][2]] = ins[i+1][0]
        m = re.match(r"^(e..),\[(e..)([+-]0x[0-9a-f]+)\]$", x)
        if op == "lea" and m and m[2] in pic: regs[m[1]] = pic[m[2]] + int(m[3], 16)
        m = re.match(r"^DWORD PTR \[esp\],(e..)$", x)
        if op == "mov" and m: arg0 = regs.get(m[1])
        if op in ("call", "jmp") and x == hex(add): names.append(cs(arg0) if arg0 else "?"); arg0 = None
    print(fn, len(names) - n0, names[n0:n0+3])
open(sys.argv[2], "w").write("// orden de registro de las variables integradas del motor (tools/mixta/refs_yy.py)\n" + "".join(f'"{n}",\n' for n in names))

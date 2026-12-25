"""Desensambla funciones por nombre (texto contenido) del ejecutable de Mac. Uso: verfn.py MACHO TEXTO [max_lineas]"""
import os, subprocess, sys, tempfile, bisect
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import macdb
b, sects, segs, syms, stubs = macdb.macho(sys.argv[1]); t = sects["__text"]; A = sorted(syms); st = stubs("__symbol_stub")
lim = int(sys.argv[3]) if len(sys.argv) > 3 else 80
for a in A:
    if sys.argv[2] in syms[a] and t[0] <= a < t[0] + t[1]:
        e = A[bisect.bisect_right(A, a)] if a != A[-1] else a + 400
        f = tempfile.NamedTemporaryFile(delete=False); f.write(b[t[2] + a - t[0]:t[2] + e - t[0]]); f.close()
        o = subprocess.run(["objdump", "-D", "-b", "binary", "-m", "i386", "-M", "intel", "--no-show-raw-insn", f"--adjust-vma={a:#x}", f.name], capture_output=True, text=True).stdout.splitlines()[7:]
        os.unlink(f.name); print("==", syms[a], e - a)
        for l in o[:lim]:
            p = l.split()
            if len(p) > 2 and p[1] == "call" and p[2].startswith("0x"): l += "   ; " + (st.get(int(p[2], 16)) or syms.get(int(p[2], 16), "?"))
            print(l)

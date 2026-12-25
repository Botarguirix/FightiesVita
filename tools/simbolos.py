"""Suma las muestras de vsrunner --sample por funcion. Uso: simbolos.py EXE MUESTRAS [n]"""
import bisect, subprocess, sys
o = subprocess.run(["nm", "-C", sys.argv[1]], capture_output=True, text=True).stdout.splitlines()
import re
M = [re.match(r'([0-9a-f]+) ([tTwW]) (.*)', l) for l in o]; S = sorted((int(m[1], 16), m[3]) for m in M if m)
base = next((int(l.split()[0], 16) for l in o if l.endswith(' __ImageBase')), 0x140000000)
A = [a for a, _ in S]; R = {}; T = 0
for l in open(sys.argv[2]):
    a, n = l.split(); a = int(a, 16) + base; n = int(n); T += n
    i = bisect.bisect_right(A, a) - 1; k = S[i][1] if 0 <= i and a - A[i] < 0x200000 else '?'
    R[k] = R.get(k, 0) + n
for k, n in sorted(R.items(), key=lambda x: -x[1])[:int(sys.argv[3]) if len(sys.argv) > 3 else 25]: print(f"{100*n/T:5.1f}% {n:5d} {k[:150]}")

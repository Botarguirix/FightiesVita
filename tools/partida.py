"""Lee o modifica la partida de Fighties (solo pruebas). partida.py ARCHIVO [SALIDA mapa.clave=valor ... | mapa.*=valor]"""
import sys, struct
def leer(t):
    b = bytes.fromhex(t); h, n = struct.unpack_from('<II', b); p = 8; m = []
    def val():
        nonlocal p
        k, = struct.unpack_from('<I', b, p); p += 4
        if k == 1: l, = struct.unpack_from('<I', b, p); p += 4; s = b[p:p+l].decode('latin1'); p += l; return s
        v, = struct.unpack_from('<d', b, p); p += 8; return v
    for _ in range(n): k = val(); m.append([k, val()])
    return m
def esc(m):
    o = struct.pack('<II', 0x192, len(m))
    for kv in m:
        for v in kv: o += struct.pack('<II', 1, len(v)) + v.encode('latin1') if isinstance(v, str) else struct.pack('<Id', 0, v)
    return o.hex().upper()
L = open(sys.argv[1], newline='').read().split('\n'); M = {}
for i, l in enumerate(L):
    l = l.strip()
    if l.startswith('92010000'): M[i] = leer(l)
if len(sys.argv) < 3:
    for i, l in enumerate(L):
        if i in M: print(i, len(M[i]), ' '.join(f"{k}={v if isinstance(v, str) else '%g' % v}" for k, v in M[i])[:900])
        else: print(i, repr(l)[:80])
else:
    for a in sys.argv[3:]:
        q, v = a.split('='); i, k = q.split('.'); i = int(i)
        for e in M[i]:
            if k in ('*', str(e[0])): e[1] = float(v)
    for i in M: L[i] = esc(M[i]) + ('\r' if L[i].endswith('\r') else '')
    open(sys.argv[2], 'w', newline='').write('\n'.join(L))

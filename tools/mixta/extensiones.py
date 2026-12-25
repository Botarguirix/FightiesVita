"""Lista de funciones de extension del juego (id, tipo de retorno 1=texto 2=numero, nombre). Uso: extensiones.py game.ios SALIDA.tsv"""
import struct, sys
b = open(sys.argv[1], "rb").read(); u = lambda a: struct.unpack_from("<I", b, a)[0]
st = lambda a: b[a:b.index(b"\0", a)].decode("latin1")
p = 8
while b[p:p+4] != b"EXTN": p += 8 + u(p + 4)
p += 8; o = []
for i in range(u(p)):
    e = u(p + 4 + 4 * i)
    for j in range(u(e + 12)):
        f = u(e + 16 + 4 * j)
        for k in range(u(f + 16)):
            g = u(f + 20 + 4 * k); o.append(f"{u(g + 4)}\t{u(g + 12)}\t{st(u(g))}\n")
open(sys.argv[2], "w").writelines(o); print(len(o), "funciones de extension")

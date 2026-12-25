"""Segmentos y secciones del ejecutable de Mac. Uso: segs.py MACHO"""
import struct, sys
b = open(sys.argv[1], "rb").read(); q = 28
for _ in range(struct.unpack_from("<I", b, 16)[0]):
    c, s = struct.unpack_from("<II", b, q)
    if c == 1:
        v = struct.unpack_from("<8I", b, q + 24); print(b[q+8:q+24].strip(b"\0").decode(), *[hex(x) for x in v[:4]])
        for i in range(v[6]):
            a = q + 56 + 68 * i; print("   ", b[a:a+16].strip(b"\0").decode(), *[hex(x) for x in struct.unpack_from("<3I", b, a + 32)])
    q += s

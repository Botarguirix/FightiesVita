"""Junta capturas BMP de 960x544 en una hoja a mitad de tamano, sin bibliotecas. Uso: hoja.py SALIDA.png COLUMNAS A.bmp B.bmp ..."""
import struct, sys, zlib
out, cols, fs = sys.argv[1], int(sys.argv[2]), sys.argv[3:]
T = []
for fn in fs:
    try: b = open(fn, 'rb').read()
    except OSError: T.append(None); print('falta', fn); continue
    off = struct.unpack_from('<I', b, 10)[0]; w, h = struct.unpack_from('<ii', b, 18); k = struct.unpack_from('<H', b, 28)[0] // 8
    st = (w * k + 3) & ~3; R = []
    e = 2 if w > 600 else 1
    for y in range(0, abs(h), e):
        r = b[off + (abs(h) - 1 - y if h > 0 else y) * st:][:w * k]; p = bytearray(w // e * 3)
        p[0::3] = r[2::e * k]; p[1::3] = r[1::e * k]; p[2::3] = r[0::e * k]; R.append(bytes(p))
    T.append(R)
g = next(t for t in T if t); H = len(g); Wb = len(g[0]); n = b'\0' * Wb; rows = []
for a in range(0, len(T), cols):
    fila = T[a:a + cols] + [None] * (cols - len(T[a:a + cols]))
    for y in range(H): rows.append(b'\0' + b''.join(t[y] if t else n for t in fila))
ch = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
open(out, 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', Wb // 3 * cols, len(rows), 8, 2, 0, 0, 0)) + ch(b'IDAT', zlib.compress(b''.join(rows), 6)) + ch(b'IEND', b''))

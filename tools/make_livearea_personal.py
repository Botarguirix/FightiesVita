"""Icono y LiveArea con las imagenes elegidas por el usuario (work/arte, fuera de git). Uso: py -3 tools/make_livearea_personal.py
La puerta tapa x 280-560, y 139-297 del fondo: por eso los personajes van al 74 % abajo a la derecha."""
from PIL import Image, ImageDraw, ImageFilter
A, D = 'work/arte/', 'runner/vita/sce_sys_personal/'
abre = lambda n, m='RGB': Image.open(A + n).convert(m)
def guarda(img, ruta):   # 8 bits con paleta completa: con otra cosa la instalacion falla (0x8010113D)
    q = img.convert('RGB').quantize(256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.FLOYDSTEINBERG)
    p = q.getpalette()[:768]; q.putpalette(p + [0] * (768 - len(p))); q.save(D + ruta, optimize=True)
    r = Image.open(D + ruta); assert r.mode == 'P' and len(r.getpalette()) == 768, ruta; print(ruta, r.size)
guarda(abre('icono.png'), 'icon0.png')
guarda(abre('fondo_logo.png'), 'pic0.png')
base = abre('fondo_logo.png').resize((840, 500), Image.LANCZOS)
e = 0.74; peq = abre('fondo.png').resize((round(960 * e), round(544 * e)), Image.LANCZOS)
m = Image.new('L', peq.size, 0); ImageDraw.Draw(m).rectangle((24, 24, peq.width + 40, peq.height + 40), fill=255); m = m.filter(ImageFilter.GaussianBlur(9))
base.paste(peq, (840 - peq.width, 500 - peq.height), m); guarda(base, 'livearea/contents/bg.png')
# puerta: el grupo con el logo; el boton Iniciar tapa y 121-153
g = abre('grupo.png', 'RGBA'); g = g.crop(g.getbbox()); puerta = Image.new('RGBA', (280, 158), (255, 254, 116, 255))
d = ImageDraw.Draw(puerta)
for y in range(0, 158, 7):
    for x in range(0, 280, 7): d.ellipse((x, y, x + 2, y + 2), fill=(255, 232, 96, 255))
h = 156; g = g.resize((round(g.width * h / g.height), h), Image.LANCZOS); puerta.alpha_composite(g, ((280 - g.width) // 2, 1))
ImageDraw.Draw(puerta).rectangle((0, 0, 279, 157), outline=(38, 38, 38, 255), width=3); guarda(puerta, 'livearea/contents/startup.png')
v = Image.open(D + 'livearea/contents/bg.png').convert('RGB'); v.paste(Image.open(D + 'livearea/contents/startup.png').convert('RGB'), (280, 139)); v.save('work/arte/vista_livearea.png')

"""Varias copias del runner de PC en el modo en linea del juego (salas de lobby.cpp), a velocidad real.
sala_pc.py NOMBRE FOTOGRAMAS [perdida%] -- teclas1 + teclas2 + ...     teclas "f:boton" (A=0 B=1 X=2 Y=3 L=4 R=5 START=9 arriba=12 abajo=13
izq=14 der=15), "f:boton:duracion" para mantener, "f:k37:duracion" tecla y fotos "f:foto". Cada copia espera a que arranque la anterior. Deja work/sala/NOMBRE/{hoja.png,1.txt,2.txt...}"""
import glob, os, shutil, subprocess, sys
from PIL import Image
a = sys.argv[1:]; i = a.index('--'); nom, F = a[0], int(a[1]); per = a[2] if i > 2 else '0'
B = int(os.environ.get('BASE', '28300')); T = [t.split() for t in ' '.join(a[i + 1:]).split('+')]; N = len(T); R = 'work/mac/Fighties.app/Contents'; D = f'work/sala/{nom}'; ps = []
shutil.rmtree(D, ignore_errors=True)
for k in range(N):
    d = f'{D}/{k+1}'; os.makedirs(d); pe = ','.join(f'127.0.0.1:{B+j}' for j in range(N) if j != k)
    if os.path.exists('work/partida_todo.sav'): shutil.copy('work/partida_todo.sav', d + '/fightiessavegame.sav')
    e = dict(os.environ, VS_FAKEPAD='1', VS_SOLOFOTOS='1', VS_SALA=f'{B+k} {pe}', VS_SALALOG='1', VS_SALAPIERDE=per)
    c = [os.path.abspath('build/pc/vsrunner.exe'), 'work/datos/vsdata', R + '/Resources', d, '--yyc', R + '/MacOS/Fighties', '--frames', os.environ.get(f'F{k+1}', str(F))]
    for t in T[k]:
        f, b, *du = t.split(':'); c += ['--hold', f, str(int(b[1:]) if b[0] == 'k' else 200 + int(b)), du[0]] if du else ['--shot', f, f'{d}/f{int(f):05d}.bmp'] if b == 'foto' else ['--key', f, str(200 + int(b))]
    ps.append(subprocess.Popen(c, env=e, stdout=open(f'{D}/{k+1}.txt', 'w'), stderr=subprocess.STDOUT))
for p in ps:
    try: p.wait(int(os.environ.get('T', '110')))
    except subprocess.TimeoutExpired: print('tiempo agotado'); [q.kill() for q in ps]
fs = [sorted(glob.glob(f'{D}/{k+1}/f*.bmp')) for k in range(N)]; w, h = 480, 272
if any(fs):
    H = Image.new('RGB', (w * max(map(len, fs)), h * N))
    for y, l in enumerate(fs):
        for x, f in enumerate(l): H.paste(Image.open(f).convert('RGB').resize((w, h)), (x * w, y * h))
    H.save(D + '/hoja.png')
for k, p in enumerate(ps): print(k + 1, 'salida', p.returncode, 'fotos', len(fs[k]))

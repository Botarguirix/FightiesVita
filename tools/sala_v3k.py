"""De 2 a 4 copias de Vita3K de ESTE proyecto en el modo en linea del juego (menu VERSUS > ONLINE).
sala_v3k.py VPK SEGUNDOS NOMBRE guion1.txt guion2.txt ...   Deja work/v3k/NOMBRE/{hoja.png,1.txt,...}. Solo cierra lo que lanza."""
import glob, os, re, shutil, subprocess, sys, time, zipfile
from PIL import Image
V, S, nom, G = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4:]; B = os.path.abspath('build/vita3k'); C = ([B] + [f'{B}/copia{k}' for k in (2, 3, 4)])[:len(G)]
O = f'work/v3k/{nom}'; shutil.rmtree(O, ignore_errors=True); os.makedirs(O); P = []; M = ('fightiessavegame.sav', 'guion.txt', 'mods.ini', 'entorno')
for k, c in enumerate(C):
    d = c + '/fs/ux0/data/fighties/save/'; a = c + '/fs/ux0/app/FIGH00001'; zipfile.ZipFile(V).extractall(a); open(a + '/pruebas', 'w').close()
    for f in M:
        if os.path.exists(d + f): os.replace(d + f, d + f + '.repo')
    for f in glob.glob(d + 'r[0-9][0-9].bmp'): os.remove(f)
    if os.path.exists('work/partida_todo.sav'): shutil.copy('work/partida_todo.sav', d + 'fightiessavegame.sav')
    shutil.copy(G[k], d + 'guion.txt'); pe = ','.join(f'127.0.0.1:{28300+j}' for j in range(len(C)) if j != k)
    open(d + 'entorno', 'w', newline='\n').write(f'VS_SALA={28300+k} {pe}\n')
    P.append(subprocess.Popen([c + '/emu/Vita3K.exe', '--frontend', 'sdl', '-r', 'FIGH00001'], cwd=c + '/emu', stdout=open(c + '/correr.log', 'w'), stderr=subprocess.STDOUT))
t = time.time()
while time.time() - t < S and any(p.poll() is None for p in P): time.sleep(.5)
fs = []
for k, (c, p) in enumerate(zip(C, P)):
    if p.poll() is None: p.kill(); p.wait()
    d = c + '/fs/ux0/data/fighties/save/'; os.remove(c + '/fs/ux0/app/FIGH00001/pruebas'); shutil.copy(d + 'vsrunner.log', f'{O}/{k+1}.txt'); fs.append([])
    for f in sorted(glob.glob(d + 'r[0-9][0-9].bmp')): q = f'{O}/{k+1}_{os.path.basename(f)}'; shutil.move(f, q); fs[-1].append(q)
    for f in M:
        if os.path.exists(d + f): os.remove(d + f)
        if os.path.exists(d + f + '.repo'): os.replace(d + f + '.repo', d + f)
    L = open(f'{O}/{k+1}.txt', errors='replace').read(); E = open(c + '/correr.log', errors='replace').read(); F = [int(x) for x in re.findall(r'room0 fps (\d+)', L)]
    print(k + 1, 'CAIDA' if 'EXCEPTION_' in E else 'fin' if '[guion] fin' in L else 'SIN TERMINAR', len(fs[-1]), 'fotos | fps', F[-12:], '|', *re.findall(r'\[audio\] mezcla[^,\n]*|\[memoria\] \d+s \| heap usado \d+', L)[-2:])
if any(fs):
    H = Image.new('RGB', (480 * max(map(len, fs)), 272 * len(fs)))
    for y, l in enumerate(fs):
        for x, f in enumerate(l): H.paste(Image.open(f).convert('RGB').resize((480, 272)), (x * 480, y * 272))
    H.save(O + '/hoja.png')

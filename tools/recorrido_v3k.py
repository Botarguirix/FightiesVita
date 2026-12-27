"""Hasta 4 recorridos a la vez, uno por copia de Vita3K de ESTE proyecto. recorrido_v3k.py VPK SEGUNDOS NOMBRE=partida.sav:guion.txt[:otro.vpk] ...
Deja en work/v3k/NOMBRE las fotos, el registro y hoja.png. Repone la partida y el guion que hubiera. Solo cierra lo que lanza."""
import sys,os,subprocess,shutil,time,zipfile,glob,re
from PIL import Image
V,S=sys.argv[1],int(sys.argv[2]); B=os.path.abspath('build/vita3k'); C=[B]+[f'{B}/copia{k}' for k in (2,3,4)]; J=[]
for c,a in zip(C,sys.argv[3:]):
    n,r=a.split('=',1); sav,g,*otro=r.split(':'); d=c+'/fs/ux0/data/fighties/save/'; zipfile.ZipFile(otro[0] if otro else V).extractall(c+'/fs/ux0/app/FIGH00001'); open(c+'/fs/ux0/app/FIGH00001/pruebas','w').close()   # sin app0:pruebas el programa ignora el guion
    for f in ('fightiessavegame.sav','guion.txt','mods.ini'):
        if os.path.exists(d+f): os.replace(d+f,d+f+'.repo')
    for f in glob.glob(d+'r[0-9][0-9].bmp'): os.remove(f)
    if sav: shutil.copy(sav,d+'fightiessavegame.sav')
    shutil.copy(g,d+'guion.txt'); J.append((n,c,d,subprocess.Popen([c+'/emu/Vita3K.exe','--frontend','sdl','-r','FIGH00001'],cwd=c+'/emu',stdout=open(c+'/correr.log','w'),stderr=subprocess.STDOUT)))
t=time.time()
while time.time()-t<S and any(j[3].poll() is None for j in J): time.sleep(.5)
for n,c,d,p in J:
    if p.poll() is None: p.kill(); p.wait()
    os.remove(c+'/fs/ux0/app/FIGH00001/pruebas')
    o=f'work/v3k/{n}/'; os.makedirs(o,exist_ok=True); [os.remove(f) for f in glob.glob(o+'r*.bmp')]
    for f in glob.glob(d+'r[0-9][0-9].bmp'): shutil.move(f,o)
    shutil.copy(d+'vsrunner.log',o+'log.txt')
    if os.path.exists(d+'fightiessavegame.sav'): shutil.copy(d+'fightiessavegame.sav',o)
    for f in ('fightiessavegame.sav','guion.txt','mods.ini'):
        if os.path.exists(d+f): os.remove(d+f)
        if os.path.exists(d+f+'.repo'): os.replace(d+f+'.repo',d+f)
    F=sorted(glob.glob(o+'r*.bmp')); L=open(o+'log.txt',errors='replace').read(); E=open(c+'/correr.log',errors='replace').read()
    if F:
        I=[Image.open(f).convert('RGB').resize((480,272)) for f in F]; H=Image.new('RGB',(480*4,272*((len(I)+3)//4))); [H.paste(i,(480*(k%4),272*(k//4))) for k,i in enumerate(I)]; H.save(o+'hoja.png')
    fps=[float(x) for x in re.findall(r'room0 fps (\d+)',L)][5:]
    print(n,'CAIDA' if 'EXCEPTION_' in E else 'fin' if '[guion] fin' in L else 'SIN TERMINAR',len(F),'fotos | fps min/medio',(min(fps),round(sum(fps)/len(fps))) if fps else '-','|',*re.findall(r'\[memoria\][^\n]*|\[audio\] mezcla[^,\n]*',L)[-2:],f'| {time.time()-t:.0f} s')

"""Vitas de verdad y copias del runner de PC (ligeras) en una misma partida por Wi-Fi: mide un combate de 4 sin tener cuatro consolas.
red_mixta.py N PASOS "FIRMA" CARPETA NUM=LANZADOR [NUM=LANZADOR...]   FIRMA: __DATE__ __TIME__ juntos del VPK instalado ("Dec 25 202619:15:19")
Las Vitas son los primeros jugadores. Solo cierra lo que lanza y no escribe direcciones en pantalla."""
import os,sys,subprocess,re,time,socket,shutil,itertools
from concurrent.futures import ThreadPoolExecutor
N,F=int(sys.argv[1]),int(sys.argv[2]); firma,out=sys.argv[3:5]; V=[x.split('=') for x in sys.argv[5:]]; P='/mnt/d/Proyectos/FightiesVita'; R='ux0:data/fighties'; U='build/vita3k/fs/ux0/data/fighties'
cuenta=itertools.count()
def W(c,t=120):   # por archivo: wsl.exe estropea los $ y las comillas de la linea de ordenes
    f=f'work/mixta_{next(cuenta)}.sh'; open(f,'w',newline='\n').write(c+'\n')
    try: return subprocess.run(['wsl.exe','-d','Ubuntu','-e','bash',P+'/'+f],stdin=subprocess.DEVNULL,capture_output=True,text=True,errors='replace',timeout=t).stdout
    except subprocess.TimeoutExpired: return ''
    finally: os.remove(f)
h=2166136261
for b in firma.encode(): h=((h^b)*16777619)&0xffffffff
for f in ('/vsdata/game.vsd','/Fighties'): h=((h^os.path.getsize(U+f))*16777619)&0xffffffff
def ip(v): return re.search(r'(?:\d+\.){3}\d+',W(f"d=$(grep -oE 'vita-agent-config[^\"/]*' {v[1]} | head -1); grep -ohE '([0-9]{{1,3}}\\.){{3}}{v[0]}\\b' /home/bota/$d/pc/*.json | head -1")).group()
I=[ip(v) for v in V]; s=socket.socket(socket.AF_INET,socket.SOCK_DGRAM); s.connect((I[0],9)); pc=s.getsockname()[0]; s.close()
D=[f'{i}:28201' for i in I]+[f'{pc}:{28201+k}' for k in range(len(V),N)]
subprocess.run([sys.executable,'work/azar_red.py',str(N),str(F),'guion','work'],check=True); shutil.rmtree(out,ignore_errors=True); os.makedirs(out)
def prep(k):
    A=V[k][1]
    if '"kind":"none"' not in W(f'timeout 40 {A} system snapshot 2>&1'): return V[k][0]+': algo abierto o no contesta'
    open(f'work/red_vita{k+1}.txt','w',newline='\n').write(f'wifi {N} 28201 {",".join(d for j,d in enumerate(D) if j!=k)} 0 {k+1}\n')
    for a,b in ((f'work/guion_red{N}_{k+1}.txt','save/guion.txt'),(f'work/red_vita{k+1}.txt','red.txt')):
        if '"verified":true' not in W(f'timeout 100 {A} fs upload --yes --overwrite {P}/{a} {R}/{b} 2>&1'): return V[k][0]+': no se pudo subir '+b
with ThreadPoolExecutor() as ex: e=[x for x in ex.map(prep,range(len(V))) if x]
if e: sys.exit(' | '.join(e))
B={'0x4000':0,'0x2000':1,'0x8000':2,'0x1000':3,'0x100':4,'0x200':5,'0x8':9,'0x10':12,'0x40':13,'0x80':14,'0x20':15}; Q='work/mac/Fighties.app/Contents'; ps=[]
for k in range(len(V),N):
    d=f'{out}/pc{k+1}'; os.makedirs(d); pe=','.join(D[j] for j in range(N) if j!=k)
    c=[os.path.abspath('build/pc/vsrunner.exe'),'work/datos/vsdata',Q+'/Resources',d,'--yyc',Q+'/MacOS/Fighties','--turbo','--frames',str(F+30)]
    for l in open(f'work/guion_red{N}_{k+1}.txt'):
        p=l.split()
        if p[1]=='boton': c+=['--key',p[0],str(200+B[p[2]])]
        elif p[1]=='foto': c+=['--shot',p[0],f'{out}/{k+1}_{p[2]}.bmp']
    ps.append(subprocess.Popen(c,env=dict(os.environ,VS_FAKEPAD='1',VS_SOLOFOTOS='1',VS_REDDATA=str(h),VS_REDLAN=pc,VS_RED=f'{N} {28201+k} {pe} 0 0 {k+1}'),stdout=open(f'{out}/{k+1}_vsrunner.log','w'),stderr=subprocess.STDOUT,creationflags=subprocess.HIGH_PRIORITY_CLASS))
t0=time.time()
with ThreadPoolExecutor() as ex: print('abrir',list(ex.map(lambda v:'accepted' in W(f'timeout 60 {v[1]} app launch FIGH00002 2>&1'),V)))
for p in ps:
    try: p.wait(max(1,F/60+75-(time.time()-t0)))
    except subprocess.TimeoutExpired: p.kill(); print('copia de PC cerrada por tiempo')
print(f'{time.time()-t0:.0f} s')
def trae(k):
    A=V[k][1]; return W(f'''for q in 1 2 3 4 5 6 7 8; do r=$(timeout 30 {A} system snapshot 2>&1); echo "$r" | grep -q '"kind":"none"' && {{ echo cerrado; break; }}; echo "$r" | grep -q '"foreground"' || timeout 60 {A} session connect >/dev/null 2>&1; sleep 4; done
for f in vsrunner.log r01.bmp r02.bmp r03.bmp r04.bmp r05.bmp; do timeout 60 {A} fs download {R}/save_red/$f {P}/{out}/{k+1}_$f >/dev/null 2>&1; done''',420).strip()
with ThreadPoolExecutor() as ex: print(list(ex.map(trae,range(len(V)))))
for k in range(1,N+1):
    f=f'{out}/{k}_vsrunner.log'; print(k,*([l[:150] for l in open(f,errors='replace').read().splitlines() if l.startswith(('red:','[red] empieza')) or '] fin' in l] if os.path.exists(f) else ['sin registro']),sep='\n   ')
    if k<=len(V) and os.path.exists(f): print(subprocess.run([sys.executable,'tools/resumen_vita.py',f],capture_output=True,text=True).stdout)
from PIL import Image,ImageChops
for r in range(1,6):
    L=[f'{out}/{k}_r0{r}.bmp' for k in range(1,N+1)]
    if all(map(os.path.exists,L)):
        L=[Image.open(i).convert('RGB') for i in L]; print('foto',r,'puntos distintos de la primera Vita (>8, >60):',[tuple(sum(max(p)>u for p in ImageChops.difference(L[0],i.resize(L[0].size)).getdata()) for u in (8,60)) for i in L[1:]])

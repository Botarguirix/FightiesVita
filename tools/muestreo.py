# Pasa el muestreo de VS_MUESTREO a funciones: muestreo.py ARCHIVO [exe] [cuantas]
import sys,subprocess,bisect,re,collections
exe=sys.argv[2] if len(sys.argv)>2 else 'build/pc/vsrunner.exe'; N=int(sys.argv[3]) if len(sys.argv)>3 else 45
sy=[]
for l in subprocess.run(['nm','-C',exe],capture_output=True,text=True,encoding='utf-8',errors='replace').stdout.splitlines():
    m=re.match(r'([0-9a-f]+) [tT] (.*)',l)
    if m: sy.append((int(m[1],16),m[2]))
sy.sort(); ad=[a for a,_ in sy]
base=min(int(l.split()[1],16) for l in subprocess.run(['objdump','-p',exe],capture_output=True,text=True).stdout.splitlines() if l.startswith('ImageBase'))
s=open('work/mixta/gen/xl_tabla.c').read(); nom=re.findall(r'"([^"]*)"',s[s.index('XL_NAME'):].split('};')[0])
fn=re.findall(r'\b(F_[0-9a-f]+|[A-Za-z_]\w*)\b',s[s.index('XL_FN'):].split('{',1)[1].split('};')[0]); mapa={f:re.sub(r'^__Z\d+(.*?)P9CInstance.*',r'\1',n) for f,n in zip(fn,nom)}
c=collections.Counter(); tot=0; fuera=0
for l in open(sys.argv[1]):
    a,n=l.split(); a=int(a,16)+base; n=int(n); tot+=n
    if a>ad[-1]+0x100000: fuera+=n; continue
    c[sy[bisect.bisect_right(ad,a)-1][1]]+=n
ju=sum(v for k,v in c.items() if k.startswith('F_'))
print(f'{tot} muestras: codigo del juego {100*ju/tot:.1f} %, bibliotecas {100*fuera/tot:.1f} %, resto (motor) {100*(tot-ju-fuera)/tot:.1f} %')
ac=0
for k,v in c.most_common(N): ac+=v; print(f'{100*v/tot:5.1f} % (ac {100*ac/tot:4.0f})  {k[:80]}  {mapa.get(k,"")}')
import os
if os.path.exists(sys.argv[1]+'.pilas'):   # coste total (con lo que llama) por funcion del juego y del motor
    inc=collections.Counter(); T=0
    for l in open(sys.argv[1]+'.pilas'):
        T+=1; vis=set()
        for x in l.split():
            a=int(x,16)+base
            if a>ad[-1]+0x100000: continue
            vis.add(sy[bisect.bisect_right(ad,a)-1][1])
        for v in vis: inc[v]+=1
    print(f'--- total con llamadas ({T} muestras)')
    for k,v in inc.most_common(int(os.environ.get('INC','70'))): print(f'{100*v/T:5.1f} %  {k[:70]}  {mapa.get(k,"")}')

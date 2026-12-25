"""Varias copias del runner de PC jugando en red. red_pc.py NOMBRE FOTOGRAMAS [perdida%] [cierra:COPIA:FOTOGRAMA] -- teclas1 + teclas2 + ...
teclas: "f:boton" (A=0 B=1 X=2 Y=3 L=4 R=5 START=9 arriba=12 abajo=13 izq=14 der=15). Fotos en FOTOS=f1,f2. Compara las huellas de todas."""
import os,sys,subprocess,re
a=sys.argv[1:]; i=a.index('--'); n,F=a[0],int(a[1]); per=0; cierra={}
for x in a[2:i]:
    if x.startswith('cierra'): _,c,f=x.split(':'); cierra[int(c)-1]=int(f)
    else: per=int(x)
T=[t.split() for t in ' '.join(a[i+1:]).split('+')]; N=len(T); R='work/mac/Fighties.app/Contents'; D=f'work/red/{n}'; ps=[]
fo=[int(x) for x in os.environ.get('FOTOS','').split(',') if x]
for k in range(N):
    d=f'{D}/{k+1}'; os.makedirs(d,exist_ok=True)
    for f in os.listdir(d): os.remove(f'{d}/{f}')
    pe=','.join(f'127.0.0.1:{28100+j}' for j in range(N) if j!=k)
    e=dict(os.environ,VS_FAKEPAD='1',VS_SOLOFOTOS='1',VS_RED=f'{N} {28100+k} {pe} 3 {per} {k+1}')
    c=[os.path.abspath('build/pc/vsrunner.exe'),'work/datos/vsdata',R+'/Resources',d,'--yyc',R+'/MacOS/Fighties','--turbo','--hash','20','--frames',str(cierra.get(k,F))]
    for t in T[k]: f,b=t.split(':'); c+=['--key',f,str(200+int(b))]
    for f in fo: c+=['--shot',str(f),f'{d}/f{f}.bmp']
    ps.append(subprocess.Popen(c,env=e,stdout=open(f'{D}/{k+1}.txt','w'),stderr=subprocess.STDOUT))
for p in ps:
    try: p.wait(int(os.environ.get('T','110')))
    except subprocess.TimeoutExpired: print('tiempo agotado'); [q.kill() for q in ps]
H=[]
for k in range(N):
    t=open(f'{D}/{k+1}.txt',errors='replace').read(); L=t+''.join(open(f'{D}/{k+1}/{f}',errors='replace').read() for f in os.listdir(f'{D}/{k+1}') if f.endswith('.log'))
    H.append({int(m[1]):m[0] for m in re.finditer(r'hash (\d+) .*',t)}); print(k+1,'ultimo',max(H[k],default=0),*[l for l in dict.fromkeys(re.findall(r'(?:red: |\[red\]).*',L)) if 'espera media' not in l][:6],sep=' | ')
c=[f for f in H[0] if all(f in h for h in H)]; m=[f for f in sorted(set().union(*H)) if len({h[f] for h in H if f in h})>1]
print(f'{len(c)} huellas en comun, distintas {len(m)}',m[:3])

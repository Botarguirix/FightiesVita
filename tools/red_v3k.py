"""N copias de Vita3K de ESTE proyecto (build/vita3k y build/vita3k/copiaK) en una partida por Wi-Fi. red_v3k.py N PASOS SEGUNDOS [vpk]
Como en RivalsVita (tools/v3k.py): cada copia con su puerto y la direccion de las otras. Guiones de work/azar_red.py. Solo cierra lo que lanza."""
import os,sys,subprocess,shutil,re,time,zipfile
N,F,S=int(sys.argv[1]),int(sys.argv[2]),int(sys.argv[3]); B=os.path.abspath('build/vita3k'); U='fs/ux0/data/fighties'; C=[B]+[f'{B}/copia{k}' for k in range(2,N+1)]
subprocess.run([sys.executable,'work/azar_red.py',str(N),str(F),'guion','work'],check=True); ps=[]
for k,c in enumerate(C):
    if k and not os.path.isdir(c+'/fs'):
        os.makedirs(c); shutil.copytree(B+'/emu',c+'/emu',ignore=shutil.ignore_patterns('*.log','texturelog','shaderlog')); shutil.copytree(B+'/fs',c+'/fs',ignore=shutil.ignore_patterns('*.log','*.bmp'))
        p=c+'/emu/config.yml'; t=open(p,encoding='utf-8').read(); t=re.sub(r'(?m)^pref-path:.*',lambda m:'pref-path: '+os.path.normpath(c+'/fs')+'\\',t); open(p,'w',encoding='utf-8').write(t)
    if len(sys.argv)>4: zipfile.ZipFile(sys.argv[4]).extractall(c+'/fs/ux0/app/FIGH00001')
    d=f'{c}/{U}'; pe=','.join(f'127.0.0.1:{28201+j}' for j in range(N) if j!=k)
    open(d+'/red.txt','w',newline='\n').write(f'wifi {N} {28201+k} {pe} 0 {k+1}\n'); g=d+'/save/guion.txt'
    if os.path.exists(g): os.replace(g,g+'.antes')
    shutil.copy(f'work/guion_red{N}_{k+1}.txt',g)
    if os.path.isdir(d+'/save_red'): [os.remove(f'{d}/save_red/{x}') for x in os.listdir(d+'/save_red')]
for k,c in enumerate(C): ps.append(subprocess.Popen([c+'/emu/Vita3K.exe','--frontend','sdl','-r','FIGH00001'],cwd=c+'/emu',stdout=open(c+'/correr.log','w'),stderr=subprocess.STDOUT))
t0=time.time()
while time.time()-t0<S and any(p.poll() is None for p in ps): time.sleep(1)
print(f'{time.time()-t0:.0f} s',[p.poll() for p in ps]); [p.kill() for p in ps if p.poll() is None]
for k,c in enumerate(C):
    g=f'{c}/{U}/save/guion.txt'; os.path.exists(g) and os.remove(g); f=f'{c}/{U}/save_red/vsrunner.log'
    if not os.path.exists(f): print(k+1,'sin registro'); continue
    L=open(f,errors='replace').read().splitlines(); shutil.copy(f,f'work/red/v3k_{N}_{k+1}.log')
    print(k+1,*[l[:150] for l in L if l.startswith('red:') or l.startswith('[red]') or 'guion]' in l],sep='\n   ')

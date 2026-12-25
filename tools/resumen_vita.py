# Resume un vsrunner.log de la Vita por tramos: menus y pelea. Uso: resumen_vita.py LOG...
import re,sys
for f in sys.argv[1:]:
    L=open(f,encoding='utf-8',errors='replace').read().splitlines(); g={'menu':[],'pelea':[]}; mem=[]; aud=[]; nuc=[]; car=[]
    for l in L:
        m=re.match(r'\[perf\] \[[^\]]+\] \S+ fps (\d+) \((\d+) frames en (\d+) ms',l); q=re.search(r'\| logica ([\d.]+)/(\d+) ms \| render ([\d.]+)/(\d+) ms',l); d=re.search(r'draws (\d+)',l)
        if m and q and int(m[3])>500: g['pelea' if d and int(d[1])>=40 else 'menu'].append((int(m[2]),int(m[3]),float(q[1]),float(q[3])))
        if l.startswith('[memoria]'): mem.append(l)
        if l.startswith('[audio] mezcla'): aud.append(float(re.search(r'mezcla ([\d.]+)',l)[1]))
        if l.startswith('[nucleos]'): nuc.append(l)
        if 'frame lento' in l: car.append(int(re.search(r'logica (\d+) ms, render (\d+)',l)[1])+int(re.search(r'render (\d+) ms',l)[1]))
        if l.startswith('[sistema] CPU'): print(f, l)
    for k,v in g.items():
        if v: n=sum(a for a,_,_,_ in v); print(f'  {k}: {1000*n/sum(b for _,b,_,_ in v):.1f} pasos/s | logica {sum(a*c for a,_,c,_ in v)/n:.1f} ms, dibujo {sum(a*c for a,_,_,c in v)/n:.1f} ms ({n} pasos)')
    print('  parones (ms):',sorted(car)[-6:],'| audio ms/frame:',aud); print('  '+'\n  '.join(nuc[-2:]+mem[-1:]))
    if not any('[guion] fin' in l for l in L): print('  OJO: el guion no llego al final')
    for l in L:
        if 'FALLO' in l or 'sin memoria' in l or 'fallos 1' in l: print('  !',l[:200])

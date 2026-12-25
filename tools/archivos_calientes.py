# Que archivos traducidos contienen las funciones que de verdad corren (muestreo del PC + registro de la Vita). Uso: archivos_calientes.py REGISTRO_VITA... -> work/pgo_archivos.txt
import re,glob,sys,bisect,subprocess
s=open('work/mixta/gen/xl_tabla.c').read(); nom=re.findall(r'"([^"]*)"',s[s.index('XL_NAME'):].split('};')[0]); fs=re.findall(r'\b(F_[0-9a-f]+)\b',s[s.index('XL_FN'):].split('{',1)[1].split('};')[0])
lim=lambda n:re.sub(r'^__Z\d+(.*?)P9CInstance.*',r'\1',n)
por={}
for f,n in zip(fs,nom): por.setdefault(lim(n),f)
hot=set()
for a in sys.argv[1:]:
    for l in open(a,encoding='utf-8',errors='replace'):
        m=re.match(r'\[muestreo\] \w+ (?:propio|total)\s+([\d.]+)%\s+(\S+)',l)
        if m and m[2] in por: hot.add(por[m[2]])
print('de la consola',len(hot))
exe='build/pc/vsrunner.exe'; sy=[]
for l in subprocess.run(['nm','-C',exe],capture_output=True,text=True,encoding='utf-8',errors='replace').stdout.splitlines():
    m=re.match(r'([0-9a-f]+) [tT] (.*)',l)
    if m: sy.append((int(m[1],16),m[2]))
sy.sort(); ad=[a for a,_ in sy]; base=min(int(l.split()[1],16) for l in subprocess.run(['objdump','-p',exe],capture_output=True,text=True).stdout.splitlines() if l.startswith('ImageBase'))
for p in glob.glob('work/mu/*/m.txt.pilas'):
    for l in open(p):
        for a in l.split():
            a=int(a,16)+base
            if a<ad[-1]+0x100000:
                n=sy[bisect.bisect_right(ad,a)-1][1]
                if n.startswith('F_'): hot.add(n.split('.')[0].split(' ')[0])
en={}
for f in glob.glob('work/mixta/gen/xl_[0-9]*.c'):
    for n in re.findall(r'(?m)^void (F_[0-9a-f]+)\(CPU \*c\) \{',open(f).read()): en[n]=f.replace('\\','/').split('/')[-1][:-2]
A=sorted({en[h] for h in hot if h in en}); open('work/pgo_archivos.txt','w',newline='\n').write('\n'.join(A)+'\n'); print(len(hot),'funciones en',len(A),'archivos')

# Resume [escribe] (YYC_ESCRIBE): variable, veces y cadena de funciones del juego. Uso: quien_escribe.py log
import sys,subprocess,re,bisect,collections
exe='build/pc/vsrunner.exe'; sy=[]
for l in subprocess.run(['nm',exe],capture_output=True,text=True).stdout.splitlines():
    m=re.match(r'([0-9a-f]+) [tT] (.*)',l)
    if m: sy.append((int(m[1],16),m[2]))
sy.sort(); ad=[a for a,_ in sy]; base=min(int(l.split()[1],16) for l in subprocess.run(['objdump','-p',exe],capture_output=True,text=True).stdout.splitlines() if l.startswith('ImageBase'))
s=open('work/mixta/gen/xl_tabla.c').read(); nom=re.findall(r'"([^"]*)"',s[s.index('XL_NAME'):].split('};')[0])
fn=re.findall(r'\b(F_[0-9a-f]+)\b',s[s.index('XL_FN'):].split('{',1)[1].split('};')[0]); mapa={f:re.sub(r'^__Z\d+(gml_Script_|gml_Object_)?(.*?)P9CInstance.*',r'\2',n) for f,n in zip(fn,nom)}
c=collections.Counter(); vars_=collections.defaultdict(collections.Counter)
for l in open(sys.argv[1],encoding='utf-8',errors='replace'):
    if '[escribe]' not in l: continue
    p=l[l.index('[escribe]'):].split(); ch=[]
    for x in p[3:]:
        a=sy[bisect.bisect_right(ad,int(x,16)+base)-1][1]
        if a in mapa: ch.append(mapa[a])
    k=' < '.join(ch[:5]); c[k]+=1; vars_[k][p[1]+'.'+p[2]]+=1
for k,n in c.most_common(60): print(n,k,'|',' '.join(f'{a}x{b}' for a,b in vars_[k].most_common(8)))

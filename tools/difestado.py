# Compara dos volcados VS_DUMPYY: que casillas de que objetos cambian. Uso: difestado.py A B
import sys,re,collections
def lee(f):
    r={}
    for l in open(f,encoding='utf-8',errors='replace'):
        i=l.find('[dumpyy]')
        if i<0: continue
        p=l[i:].split(); d={}; pre=p[5:]; k=0
        while k<len(pre):
            if '=' in pre[k]: a,b=pre[k].split('=',1); d[a]=b; k+=1
            else: d[pre[k]]=pre[k+1] if k+1<len(pre) else ''; k+=2
        r[p[4]]=(p[2],d)
    return r
a,b=lee(sys.argv[1]),lee(sys.argv[2]); c=collections.Counter(); ej={}
for i in a:
    if i not in b: c[('solo A',a[i][0])]+=1; continue
    for k in set(a[i][1])|set(b[i][1]):
        x,y=a[i][1].get(k,'0'),b[i][1].get(k,'0')
        if x!=y: c[(a[i][0],k)]+=1; ej.setdefault((a[i][0],k),(x,y))
print(len(a),len(b))
for k,n in sorted(c.items()): print(k,n,ej.get(k))

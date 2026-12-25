# Resume una funcion traducida en pseudocodigo legible. Uso: leer_gml.py F_xxxx
import re,sys,glob
fn=sys.argv[1]
for f in glob.glob('work/mixta/gen/xl_[0-9]*.c'):
    t=open(f).read(); m=re.search(r'^void %s\(CPU \*c\) \{'%fn,t,re.M)
    if m: break
j=t.find('\nvoid ',m.end()); b=t[m.start(): j if j>0 else len(t)]
s=open('work/mixta/gen/xl_tabla.c').read(); nom=re.findall(r'"([^"]*)"',s[s.index('XL_NAME'):].split('};')[0]); fs=re.findall(r'\b(F_[0-9a-f]+)\b',s[s.index('XL_FN'):].split('{',1)[1].split('};')[0]); N=dict(zip(fs,nom))
reg={}; st={}
def val(e):
    e=e.replace('(uint32_t)','').strip()
    while e.startswith('(') and e.endswith(')'):
        d=0
        for i,ch in enumerate(e):
            d+=(ch=='(')-(ch==')')
            if d==0 and i<len(e)-1: return e
        e=e[1:-1]
    return e
def fmt(e):
    e=val(e); e=re.sub(r'0xffffff([0-9a-f]{2})u',lambda m:'-%d'%(256-int(m[1],16)),e); e=re.sub(r'0xffff([0-9a-f]{4})u',lambda m:'-%d'%(65536-int(m[1],16)),e)
    e=re.sub(r'0x([0-9a-f]+)u',lambda m:'*' if m[1]=='80000000' else str(int(m[1],16)),e); e=re.sub(r'\bebp\+-(\d+)',r'v\1',e); e=re.sub(r'\bebp\+(\d+)',r'arg\1',e)
    return e.replace('QD(LD64S(','(').replace('cvtt_d','int')[:60]
for l in b.splitlines():
    l=l.strip()
    m=re.match(r'ST32S\(\(uint32_t\)\(esp(?:\+0x([0-9a-f]+)u)?\), (.*)\);$',l)
    if m: e=val(m[2]); st[int(m[1] or '0',16)]=reg.get(e,fmt(e)); continue
    m=re.match(r'(e[a-ds][xpi]) = (.*);$',l)
    if m: e=val(m[2]); reg[m[1]]=reg.get(e,fmt(e)); continue
    m=re.search(r'((?:IMP_|F_)\w+)\(c\)',l)
    if m:
        n=m[1]; n=re.sub(r'^IMP_E__Z\d*','',N.get(n,n)); n=re.sub(r'^__Z\d+','',n); print('  %s(%s)'%(n[:46],', '.join(str(st[k]) for k in sorted(st)))); st={}; reg['eax']='='; continue
    if re.match(r'L\w+:;',l) or 'goto' in l or 'return' in l: print(l[:60]); continue
    if re.search(r'x\d\b|ST64|ST32\(|FPUSH|F87',l): print('    . '+re.sub(r'\(uint32_t\)','',l)[:130])

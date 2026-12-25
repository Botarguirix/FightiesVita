# Hace que las funciones traducidas con version directa (NAT_x en work/mixta/atajos_juego.inc) la prueben al entrar. Se puede repetir.
import re,glob
pon=set(re.findall(r'int NAT_([0-9a-f]+)\(',open('work/mixta/atajos_juego.inc',encoding='utf-8').read()))
lin=set(re.findall(r'void NATL_([0-9a-f]+)\(',open('work/mixta/atajos_juego.inc',encoding='utf-8').read()))   # NATL_x: a mitad de funcion, justo tras la etiqueta Lx
for f in sorted(glob.glob('work/mixta/gen/xl_[0-9]*.c')):
    t=open(f,newline='').read(); crlf='\r\n' in t; t=t.replace('\r\n','\n'); o=t
    n=re.sub(r'  \{ extern int NAT_\w+\(CPU \*\); if \(NAT_\w+\(c\)\) return; \}\n','',t)
    n=re.sub(r'(?m)^void F_([0-9a-f]+)\(CPU \*c\) \{\n',lambda m:m[0]+('  { extern int NAT_%s(CPU *); if (NAT_%s(c)) return; }\n'%(m[1],m[1]) if m[1] in pon else ''),n)
    n=re.sub(r'  \{ extern void NATL_\w+\(CPU \*\); SAVE\(\); NATL_\w+\(c\); \}\n','',n)
    n=re.sub(r'(?m)^L([0-9a-f]+):;\n',lambda m:m[0]+('  { extern void NATL_%s(CPU *); SAVE(); NATL_%s(c); }\n'%(m[1],m[1]) if m[1] in lin else ''),n)
    if n!=o: open(f,'w',newline='').write(n.replace('\n','\r\n') if crlf else n); print('cambiado',f)

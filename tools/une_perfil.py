# Separa perfil.bin (lo escribe la version VS_PGO=gen al acabar el guion) en .gcda junto a sus objetos, con el resumen 0xa1000000 que la libreria de Vita no escribe
# (sin el, el compilador ignora el perfil sin avisar). Uso: une_perfil.py perfil.bin...   Varias partidas: se suman.
import struct,sys,os
T={}
for r in sys.argv[1:]:
    d=open(r,'rb').read(); i=0; vistos=0
    while i<len(d):
        l,=struct.unpack_from('<I',d,i); n=d[i+4:i+4+l].decode().replace('\\','/'); i+=4+l; t,=struct.unpack_from('<I',d,i); b=bytearray(d[i+4:i+4+t]); i+=4+t; vistos+=1
        assert b[:4]==b'adcg',n
        # contadores: posicion -> valores
        j=16; c=[]
        while j+8<=len(b):
            tag,ln=struct.unpack_from('<Ii',b,j); j+=8
            if tag==0: break
            if ln<0: c.append((tag,ln,None)); continue
            c.append((tag,ln,list(struct.unpack_from(f'<{ln//8}q',b,j)) if tag==0x01a10000 else bytes(b[j:j+ln]))); j+=ln
        if n not in T: T[n]=(bytes(b[:16]),c)
        else:
            v=T[n][1]; assert len(v)==len(c) and T[n][0][8:12]==bytes(b[8:12]),n
            for k,(a,e) in enumerate(zip(v,c)):
                assert a[0]==e[0]
                if a[2] is None: v[k]=e
                elif e[2] is not None and a[0]==0x01a10000: v[k]=(a[0],a[1],[x+y for x,y in zip(a[2],e[2])])
    print(r,vistos,'archivos')
tope=max((max(v) for _,c in T.values() for t,l,v in c if t==0x01a10000 and v),default=0); pas=len(sys.argv)-1
for n,(cab,c) in T.items():
    o=bytearray(cab)+struct.pack('<IIII',0xa1000000,8,pas,min(tope,2**32-1))
    for t,l,v in c:
        o+=struct.pack('<Ii',t,l)
        if v is not None: o+=struct.pack(f'<{len(v)}q',*v) if t==0x01a10000 else v
    o+=struct.pack('<II',0,0); open(n,'wb').write(o)
print(len(T),'gcda escritos; ejemplo',sorted(T)[0],'contador mas alto',tope)

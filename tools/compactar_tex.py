# Laminas a la mitad de memoria sin perder dibujo: DXT5 -> DXT1 con transparencia de si/no; los dibujos con transparencias suaves se copian
# tal cual (bloques DXT5 identicos) a laminas nuevas. Escribe tex/ y game.vsd. Uso: compactar_tex.py VSDATA_ORIGEN SALIDA
import sys,os,struct,shutil,ctypes,numpy as np
sys.path.insert(0,os.path.dirname(__file__))
from alfa_paginas import lee,dds
O,S=sys.argv[1:3]; os.makedirs(S+'/tex',exist_ok=True)
Z=ctypes.CDLL(os.environ.get('LZ4COMP') or os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))),'build','pc','lz4comp.dll')); Z.comprime.restype=ctypes.c_size_t; Z.comprime.argtypes=[ctypes.c_char_p,ctypes.c_size_t,ctypes.c_char_p,ctypes.c_size_t]
def guarda(k,w,h,fmt,b):
    cap=len(b)+len(b)//200+64; d=ctypes.create_string_buffer(cap); n=Z.comprime(b,len(b),d,cap); z=d.raw[:n]
    if not n or n>=len(b): n=0; z=b
    open(f'{S}/tex/{k}.vdx','wb').write(b'VDX4'+struct.pack('<7I',w,h,w,h,fmt,len(b),n)+z)
v=open(O+'/game.vsd','rb').read(); p=8
def u32():
    global p; x=struct.unpack_from('<I',v,p)[0]; p+=4; return x
def cad():
    global p; n=u32(); p+=n
cad(); u32(); u32(); n=u32(); p+=4*n
for _ in range(u32()): cad()
ptex=p; nt=u32(); tam=[struct.unpack_from('<2i',v,p+8*k) for k in range(nt)]; p+=8*nt
ntp=u32(); ptp=p; T=[list(struct.unpack_from('<10Hi',v,p+24*k)) for k in range(ntp)]; p+=24*ntp; fin=p
print(nt,'laminas',ntp,'dibujos')
P=[lee(f'{O}/tex/{k}.vdx') for k in range(nt)]
def rgb565(c): return np.stack([(c>>11&31)*255//31,(c>>5&63)*255//63,(c&31)*255//31],-1).astype(np.int32)
A=[]; suaves={}
for k,(mg,w,h,fmt,b) in enumerate(P): A.append(dds(w,h,fmt,b))
for i,t in enumerate(T):
    sx,sy,sw,sh,tex=t[0],t[1],t[2],t[3],t[10]
    if tex<0: continue
    a=A[tex][sy:sy+sh,sx:sx+sw,3]
    if ((a>8)&(a<247)).any(): suaves.setdefault((tex,sx,sy,sw,sh),[]).append(i)
print('dibujos con transparencia suave:',len(suaves),'area',sum(s[3]*s[4] for s in suaves),'max',max(suaves,key=lambda s:s[3]*s[4]))
# colocar en laminas nuevas por estantes, alineado a bloques de 4
N=[]; W=H=2048; est=[]
for r in sorted(suaves,key=lambda s:-s[4]):
    tex,sx,sy,sw,sh=r; bx0,by0,bx1,by1=sx//4,sy//4,(sx+sw+3)//4,(sy+sh+3)//4; bw,bh=bx1-bx0+1,by1-by0+1; listo=False   # +1: hueco entre dibujos
    for e in est:
        if e[2]>=bh and e[3]+bw<=W//4: listo=True; break
    if not listo:
        n=len(N)-1; y=max([e[1]+e[2] for e in est if e[0]==n],default=0)
        if n<0 or y+bh>H//4: N.append(np.zeros((H//4,W//4,16),np.uint8)); n+=1; y=0
        e=[n,y,bh,0]; est.append(e)
    src=np.frombuffer(P[tex][4],np.uint8).reshape(P[tex][2]//4,P[tex][1]//4,16)
    assert P[tex][3]==0x83F3
    N[e[0]][e[1]:e[1]+by1-by0,e[3]:e[3]+bx1-bx0]=src[by0:by1,bx0:bx1]
    for i in suaves[r]: T[i][0]=e[3]*4+sx%4; T[i][1]=e[1]*4+sy%4; T[i][10]=nt+e[0]
    e[3]+=bw
alto=[max(e[1]+e[2] for e in est if e[0]==n)*4 for n in range(len(N))]; hh=[]
for n,b in enumerate(N):
    h=4
    while h<alto[n]: h*=2
    hh.append(h); guarda(nt+n,W,h,0x83F3,b[:h//4].tobytes())
print('laminas nuevas:',list(zip([W]*len(N),hh)))
tot=0; peor=0
for k,(mg,w,h,fmt,b) in enumerate(P):
    B=np.frombuffer(b,np.uint8).reshape(-1,16); c=B[:,8:12].copy().view('<u2'); idx=B[:,12:16].copy().view('<u4')[:,0]
    im=A[k].reshape(h//4,4,w//4,4,4).transpose(0,2,1,3,4).reshape(-1,16,4); vis=im[...,3]>=128
    out=np.zeros((len(B),8),np.uint8); full=vis.all(1); nada=~vis.any(1); mix=~full&~nada
    # opacos: los mismos colores; DXT1 pide c0>c1 para sus 4 tonos (si no, se cambian de sitio y se invierten los indices)
    c0,c1=c[:,0].astype(np.uint32),c[:,1].astype(np.uint32); x=idx.copy(); sw=c0<c1; x[sw]^=0x55555555; ig=c0==c1; x[ig]=0
    a0=np.where(sw,c1,c0); a1=np.where(sw,c0,c1)
    # vacios
    a0[nada]=0; a1[nada]=0; x[nada]=0xFFFFFFFF
    # mezclados: 3 tonos + transparente; se prueba cada pareja de los 4 tonos originales y se queda la que menos se aparta
    m=np.nonzero(mix)[0]
    if len(m):
        r=im[m][...,:3].astype(np.int32); vm=vis[m]; e0,e1=rgb565(c0[m]),rgb565(c1[m]); q=[e0,e1,(2*e0+e1)//3,(e0+2*e1)//3]
        def a565(z): return ((z[:,0]*31+127)//255<<11|(z[:,1]*63+127)//255<<5|(z[:,2]*31+127)//255).astype(np.uint32)
        q5=[c0[m],c1[m],a565(q[2]),a565(q[3])]; mej=np.full(len(m),1<<60,np.int64); b0=q5[0].copy(); b1=q5[1].copy(); bi=np.zeros((len(m),16),np.uint32)
        for i in range(4):
            for j in range(i,4):
                u0,u1=np.minimum(q5[i],q5[j]),np.maximum(q5[i],q5[j]); p0,p1=rgb565(u0),rgb565(u1); pal=np.stack([p0,p1,(p0+p1)//2],1)
                d=((r[:,:,None]-pal[:,None])**2).sum(3); ix=d.argmin(2); er=(d.min(2)*vm).sum(1); g=er<mej
                mej[g]=er[g]; b0[g]=u0[g]; b1[g]=u1[g]; bi[g]=ix[g]
        bi[~vm]=3; a0[m]=b0; a1[m]=b1; x[m]=(bi<<(2*np.arange(16,dtype=np.uint32))).sum(1).astype(np.uint32)
        peor=max(peor,float(np.sqrt(mej.max()/16)))
    out[:,0:2]=a0.astype('<u2').view(np.uint8).reshape(-1,2); out[:,2:4]=a1.astype('<u2').view(np.uint8).reshape(-1,2); out[:,4:8]=x.astype('<u4').view(np.uint8).reshape(-1,4)
    guarda(k,w,h,0x83F1,out.tobytes()); tot+=len(B)*8
    R=dds(w,h,0x83F1,out.tobytes()).astype(int); I=A[k].astype(int); v2=(I[...,3]>=128); d=abs(R-I)[...,:3].max(2)[v2]
    if ((R[...,3]>127)!=v2).any(): print('OJO alfa distinta en',k)
    print(k,'mezclados %d%%'%(100*len(m)//len(B)),'texeles cambiados >8: %.3f%%'%(100*(d>8).mean()),'max',d.max())
tot+=sum(W*h for h in hh); print('memoria total %.1f MB'%(tot/1048576))
new=v[:ptex]+struct.pack('<I',nt+len(N))+b''.join(struct.pack('<2i',*t) for t in tam)+b''.join(struct.pack('<2i',W,h) for h in hh)+struct.pack('<I',ntp)+b''.join(struct.pack('<10Hi',*t) for t in T)+v[fin:]
open(S+'/game.vsd','wb').write(new)
open(S+'/tex/compacto.ok','w').write('%d\n'%(nt+len(N)))
import glob
for f in glob.glob(O+'/*'):   # lo demas, igual
    n=os.path.basename(f)
    if n in('tex','game.vsd'): continue
    (shutil.copytree(f,S+'/'+n,dirs_exist_ok=True) if os.path.isdir(f) else shutil.copy2(f,S))

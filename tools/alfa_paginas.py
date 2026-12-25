# Que transparencias usa cada lamina .vdx (DXT5): % de texeles visibles con alfa intermedio. Uso: alfa_paginas.py CARPETA_TEX
import sys,struct,glob,os,io,numpy as np
from PIL import Image
def lz4(src,n):
    o=bytearray(); i=0
    while i<len(src):
        t=src[i]; i+=1; l=t>>4
        if l==15:
            while True:
                b=src[i]; i+=1; l+=b
                if b!=255: break
        o+=src[i:i+l]; i+=l
        if len(o)>=n or i>=len(src): break
        off=src[i]|src[i+1]<<8; i+=2; m=(t&15)
        if m==15:
            while True:
                b=src[i]; i+=1; m+=b
                if b!=255: break
        m+=4; p=len(o)-off
        if off>=m: o+=o[p:p+m]
        else:
            s=bytes(o[p:]); o+=(s*(m//off+1))[:m]
    return bytes(o[:n])
def lee(f):
    d=open(f,'rb').read(); mg=d[:4]; h=struct.unpack('<7I',d[4:32]); w,hh,rw,rh,fmt,n,c=h
    return mg,w,hh,fmt,(lz4(d[32:32+c],n) if c else d[32:32+n])
def dds(w,h,fmt,b):
    cc=b'DXT5' if fmt==0x83F3 else b'DXT1'
    hd=struct.pack('<4sIIIIIII44xII4sIIIII5I',b'DDS ',124,0x81007,h,w,len(b),0,0,32,4,cc,0,0,0,0,0,0x1000,0,0,0,0)
    return np.asarray(Image.open(io.BytesIO(hd+b)).convert('RGBA'))
if __name__=='__main__':
    for f in sorted(glob.glob(sys.argv[1]+'/*.vdx'),key=lambda x:int(os.path.basename(x)[:-4])):
        mg,w,h,fmt,b=lee(f); a=dds(w,h,fmt,b)[...,3]; vis=(a>0).sum(); med=((a>8)&(a<247)).sum()
        print(os.path.basename(f),mg.decode(),w,h,hex(fmt),os.path.getsize(f)//1024,'KB visibles %d%%'%(100*vis//a.size),'intermedios',med,'valores',len(np.unique(a)))

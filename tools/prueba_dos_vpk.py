"""Comprueba en Vita3K que el VPK manual ignora un guion y el de pruebas lo obedece. prueba_dos_vpk.py MANUAL PRUEBAS"""
import os,sys,subprocess,shutil,time,zipfile
B=os.path.abspath('build/vita3k'); J=[]
for n,c,v,t in (('manual',B,sys.argv[1],'FIGH00001'),('pruebas',B+'/copia2',sys.argv[2],'FIGH00002')):
    a=f'{c}/fs/ux0/app/{t}'; d=c+'/fs/ux0/data/fighties'; shutil.rmtree(a,ignore_errors=True); zipfile.ZipFile(v).extractall(a)
    for f in (d+'/red.txt',d+'/save/vsrunner.log',d+'/save/dv.bmp'): os.path.exists(f) and os.remove(f)
    open(d+'/save/guion.txt','w',newline='\n').write('1000 boton 0x4000 6\n1230 boton 0x4000 6\n1500 foto dv\n1520 fin\n')
    J.append((n,d,subprocess.Popen([c+'/emu/Vita3K.exe','--frontend','sdl','-r',t],cwd=c+'/emu',stdout=open(c+'/correr.log','w'),stderr=subprocess.STDOUT)))
t0=time.time()
while time.time()-t0<55 and any(p.poll() is None for _,_,p in J): time.sleep(1)
for n,d,p in J:
    vivo=p.poll() is None; vivo and p.kill(); os.remove(d+'/save/guion.txt'); f=d+'/save/vsrunner.log'
    L=open(f,errors='replace').read().splitlines() if os.path.exists(f) else []
    print(n,'| sigue abierto' if vivo else '| se cerro solo','| lineas del registro',len(L),'| fps',sum(' fps ' in l for l in L),'| guion',[l for l in L if 'guion]' in l],'| foto',os.path.exists(d+'/save/dv.bmp'))

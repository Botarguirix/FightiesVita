"""De un VPK compilado saca dos con el mismo programa: manual (FIGH00001, sin nada automatico) y pruebas (FIGH00002, "Fighties Pruebas", con app0:pruebas:
admite guion.txt y demas archivos de prueba). dos_vpk.py ENTRADA SALIDA_MANUAL SALIDA_PRUEBAS"""
import sys,zipfile,struct
def sfo(b,cambios):
    assert b[:4]==b'\0PSF'; b=bytearray(b); kt,dt,n=struct.unpack_from('<III',b,8); hechos=0
    for i in range(n):
        ko,fmt,ln,mx,do=struct.unpack_from('<HHIII',b,20+16*i); k=bytes(b[kt+ko:b.index(0,kt+ko)]).decode()
        if k in cambios:
            v=cambios[k].encode()+b'\0'; assert len(v)<=mx,(k,mx); b[dt+do:dt+do+mx]=v.ljust(mx,b'\0'); struct.pack_into('<I',b,20+16*i+4,len(v)); hechos+=1
    assert hechos==len(cambios),'faltan claves en param.sfo'; return bytes(b)
def copia(ent,sal,prueba):
    with zipfile.ZipFile(ent) as a, zipfile.ZipFile(sal,'w',zipfile.ZIP_DEFLATED) as z:
        assert 'pruebas' not in a.namelist()
        for i in a.infolist():
            d=a.read(i); z.writestr(i.filename,sfo(d,{'TITLE_ID':'FIGH00002','TITLE':'Fighties Pruebas','STITLE':'Fighties Pruebas'}) if prueba and i.filename=='sce_sys/param.sfo' else d)
        if prueba: z.writestr('pruebas','1\n')
copia(sys.argv[1],sys.argv[2],False); copia(sys.argv[1],sys.argv[3],True)
for f in sys.argv[2:4]: z=zipfile.ZipFile(f); print(f,z.testzip() or 'bien',len(z.namelist()),'archivos','pruebas' in z.namelist())

"""paso8.py ON|OFF caso (con BUILD.lock): como prueba_net.py con otra forma de entrar.
casos: auto-<version> (protocolo 0, detecta) | mudo (no contesta a la deteccion, tras mudo.py) | guardado-<version>-<era>-<version2> (pulsaciones en Agregar servidor)
fijo-<version>-<protocolo> (autoconnect con otro numero)"""
import sys,os,shutil,subprocess
H=os.path.dirname(os.path.abspath(__file__)); ROOT=os.path.abspath(os.path.join(H,'..','..')); op,caso=sys.argv[1:3]; p=caso.split('-')
src=open(H+r'\prueba_net.py',encoding='utf-8').read().split('\nfor v in (sys.argv')[0]
if p[0]=='guardado':
    a="open(BIN+r'\\iso\\autoconnect.txt','w').write('10.0.2.2 %d %d\\n'%(port,proto))"; assert a in src
    src=src.replace(a,"open(BIN+r'\\iso\\guardado.txt','w').write('10.0.2.2:%%d %s %s\\n'%%port)"%(p[2],p[3]))
sys.argv=['x',ROOT+r'\xbox-tools\artifacts\extract-xiso.exe']; __file__=H+r'\prueba_net.py'; exec(src)
v='1.7.10' if p[0]=='mudo' else p[1]; t=list(V[v]); m=None
if p[0] in('auto','mudo'): t[4]=0
if p[0]=='fijo': t[4]=int(p[2])
shutil.copy2(BIN+r'\n17-%s.xbe'%op,BIN+r'\iso\default.xbe')
CAPV=CAP; CAP=CAPV+r'\8-%s-%s'%(op,caso); os.makedirs(CAP,exist_ok=True)
for f in ('autoconnect.txt','guardado.txt','sesion245.txt'):
    if os.path.exists(BIN+'\\iso\\'+f): os.remove(BIN+'\\iso\\'+f)
try:
    if p[0]=='mudo':
        # el servidor arranca en su puerto; solo el juego va por el mudo
        m=subprocess.Popen([sys.executable,'-u',H+r'\paso7\mudo.py','25646',str(t[3])],stdout=open(CAP+r'\mudo.txt','w')); t[3]=25646
    V[v]=tuple(t); una(v)
finally:
    if m: m.kill()
    if os.path.exists(BIN+r'\iso\guardado.txt'): os.remove(BIN+r'\iso\guardado.txt')
r=open(CAP+'\\%s-xbox.txt'%v,errors='replace').read().splitlines()
vistos=set()
for l in r:
    if any(k in l for k in ('BUILD 1','auto-detect','adapter','poll','sesion245','reqProto','xception','crash')) and l not in vistos and len(vistos)<25: vistos.add(l); print('  '+l[:190])
import re
libre=[int(x) for l in r for x in re.findall(r'free=(\d+)KB',l)]
print('  libre KB min/ult',min(libre) if libre else '-',libre[-1] if libre else '-')

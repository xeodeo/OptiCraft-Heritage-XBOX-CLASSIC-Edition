"""Buzon 245, paso 7: el mismo guion en el Java 1.7.10 de verdad y en el nuestro, con lo que manda cada uno apuntado.
uso (con BUILD.lock): python paso7.py JAVA|ON|OFF guion [retraso_ms]. Cierra solo lo que abre."""
import glob,sys,os,subprocess,time,re,shutil
from puente import Puente
quien,guion=sys.argv[1:3]; ret=int(sys.argv[3]) if len(sys.argv)>3 else 0; H=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
src=open(H+r'\prueba_net.py',encoding='utf-8').read().split('def una(v):')[0]
ROOT=os.path.abspath(os.path.join(H,'..','..')); sys.argv=['x',ROOT+r'\xbox-tools\artifacts\extract-xiso.exe']; __file__=H+r'\prueba_net.py'; exec(src)
n='7-%s-%s%s'%(quien,guion,'-%dms'%ret if ret else ''); log=CAP+'\\%s-servidor.txt'%n; net=CAP+'\\%s-cliente.txt'%n; open(net,'w').close()
_,jar,java,_,proto,_=V['1.7.10']; d=ROOT+r'\buzon-xbox\245-pruebas\srv1710'
for z in glob.glob(d+r'\world\playerdata\*')+glob.glob(d+r'\world\stats\*')+glob.glob(d+r'\world\region\*.mca'): os.remove(z)   # mundo y jugador nuevos: nada de la sesion anterior
f=open(log,'wb'); s=subprocess.Popen([java,'-Xmx1G','-jar',jar,'nogui'],cwd=d,stdin=subprocess.PIPE,stdout=f,stderr=subprocess.STDOUT)
rd=lambda: open(log,errors='replace').read(); rn=lambda: open(net,errors='replace').read()
def cmd(c,p=.05): s.stdin.write((c+'\n').encode()); s.stdin.flush(); time.sleep(p)
def o(c,seg=.6): P.nota('--- '+c); cmd('tellraw Player {"text":"#%s"}'%c.replace('"','\\"'),seg)
def mira(c,pat,seg=.8):
    a=len(rd()); cmd(c,seg); r=rd()[a:].strip(); print('  %-60s %s | %s'%(c[:60],'BIEN' if re.search(pat,r) else 'MAL',re.sub(r'\[[^]]*\] ?','',r)[-150:].replace('\n',' / ')))
def guardado(t,id=None):
    cmd('save-all',1.5); import gzip; b=b''.join(gzip.open(z).read() for z in glob.glob(d+r'\world\playerdata\*.dat')); ok=(b'\x02\x00\x02id'+id.to_bytes(2,'big') in b) if id else t.encode() in b; print('  guardado %-20s %s'%(t,'BIEN' if ok else 'MAL'))
def foto(k):
    if x: subprocess.run(['powershell','-NoProfile','-ExecutionPolicy','Bypass','-File',SP+r'\cap208.ps1','-Out',CAP+'\\%s-%s.png'%(n,k),'-XPid',str(x.pid)],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
l=x=None; iso_d=BIN+r'\iso'; ses=iso_d+r'\sesion245.txt'; P=Puente(25645,25640,CAP+'\\%s-cable.txt'%n,ret)
try:
    t=time.time()
    while 'For help, type' not in rd():
        if time.time()-t>100 or s.poll() is not None: sys.exit('SERVIDOR NO ARRANCA')
        time.sleep(.5)
    for c in ['time set 6000','weather clear','gamerule doMobSpawning false','gamerule doDaylightCycle false','gamerule keepInventory true','gamerule commandBlockOutput false','difficulty 1','setworldspawn 0 100 0','op Player']: cmd(c)
    if quien=='JAVA':
        J=ROOT+r'\buzon-xbox\245-pruebas\java1710'; os.makedirs(J+r'\juego',exist_ok=True); open(J+r'\juego\options.txt','w').write('pauseOnLostFocus:false\nrenderDistance:4\nmaxFps:60\nsoundCategory_master:0.0\nlang:es_ES\ntutorialStep:none\n')
        cp=';'.join([J+r'\cls',J+r'\mc-publico.jar']+glob.glob(J+r'\lib\*.jar'))
        x=subprocess.Popen([J8,'-Xmx1G','-Djava.library.path='+J+r'\nat','-cp',cp,'Ref17','--username','Player','--version','1.7.10','--gameDir',J+r'\juego','--assetsDir',J+r'\juego\assets','--assetIndex','1.7.10','--accessToken','0','--userProperties','{}','--server','127.0.0.1','--port','25645'],cwd=J+r'\juego',stdout=open(net,'wb'),stderr=subprocess.STDOUT)
    else:
        open(iso_d+r'\autoconnect.txt','w').write('10.0.2.2 25645 %d\n'%proto); open(ses,'w').write('0 99 3 %s\n'%('again' if guion=='vuelve' else 'orders')); shutil.copy2(BIN+r'\n17-%s.xbe'%quien,iso_d+r'\default.xbe'); iso=BIN+r'\net245.iso'
        if os.path.exists(iso): os.remove(iso)
        subprocess.run([XISO,'-c',iso_d,iso],stdout=subprocess.DEVNULL,check=True); os.remove(ses)
        l=subprocess.Popen([sys.executable,'-u',SP+r'\escuchar235.py','9998',net]); x=subprocess.Popen([r'C:\RetroXeo\emulators\xemu\xemu.exe','-dvd_path',iso])
    t=time.time()
    while 'joined the game' not in rd():
        if time.time()-t>110 or x.poll() is not None: foto('noentra'); sys.exit('NO ENTRA')
        time.sleep(.3)
    print(n,'entra a los %d s'%(time.time()-t)); time.sleep(4)
    for a in range(-6,10):
        for b in range(-6,16): cmd('setblock %d 99 %d stone'%(a,b),.004)
        for y in range(100,104):
            for b in (2,): cmd('setblock %d %d %d air'%(a,y,b),.004)
    cmd('gamemode 0 Player'); cmd('clear Player'); cmd('kill @e[type=!Player]'); cmd('tp Player 0.5 100 0.5'); time.sleep(6)
    exec(open(H+r'\paso7\%s.txt'%guion,encoding='utf8').read())
    print('  juego %s'%('VIVO' if x.poll() is None else 'CERRADO'))
finally:
    for p in (x,l):
        if p: p.kill()
    time.sleep(1)
    try: cmd('stop'); s.wait(20)
    except Exception: s.kill()
    f.close()
    if os.path.exists(ses): os.remove(ses)
for q in rn().splitlines():
    if re.search(r'REF (text|mount)|text=|hand=|crash|exception|adapter=',q,re.I): print('  '+q[:200])

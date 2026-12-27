"""Buzon 245: sesion completa en el servidor 1.7.10 de prueba (colocar, romper, cofre, morir, portal, salir o libro enorme).
uso (con BUILD.lock): python sesion17.py ON|OFF leave|book   ON = protocolo 5 nativo. Cierra solo lo que abre."""
import glob,sys,os,subprocess,time,re,shutil
nat,fin=sys.argv[1:3]; H=os.path.dirname(os.path.abspath(__file__))
src=open(H+r'\prueba_net.py',encoding='utf-8').read().split('def una(v):')[0]
ROOT=os.path.abspath(os.path.join(H,'..','..')); sys.argv=['x',ROOT+r'\xbox-tools\artifacts\extract-xiso.exe']; __file__=H+r'\prueba_net.py'; exec(src)
n='17-%s-%s'%(nat,fin); log=CAP+'\\%s-consola.txt'%n; net=CAP+'\\%s-xbox.txt'%n; open(net,'w').close()
_,jar,java,_,proto,_=V['1.7.10']; d=ROOT+r'\buzon-xbox\245-pruebas\srv1710'; port=25640
for z in glob.glob(d+r'\world\playerdata\*')+glob.glob(d+r'\world\stats\*'): os.remove(z)   # sin jugador guardado: cada sesion empieza igual
f=open(log,'wb')
s=subprocess.Popen([java,'-Xmx1G','-jar',jar,'nogui'],cwd=d,stdin=subprocess.PIPE,stdout=f,stderr=subprocess.STDOUT)
rd=lambda: open(log,errors='replace').read(); rn=lambda: open(net,errors='replace').read()
_cap=cap
def cap(pid,out):
    subprocess.run(['powershell','-NoProfile','-ExecutionPolicy','Bypass','-File',SP+r'\cap208.ps1','-Out',out,'-XPid',str(pid)],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    if not os.path.exists(out) or time.time()-os.path.getmtime(out)>20: print('  SIN CAPTURA',os.path.basename(out))
def cmd(c): s.stdin.write((c+'\n').encode()); s.stdin.flush(); time.sleep(.08)
def pide(c,pat,seg=1.5):
    a=len(rd()); cmd(c); time.sleep(seg); r=rd()[a:].strip(); print('  %-34s %s | %s'%(c[:34],'BIEN' if re.search(pat,r) else 'MAL',r[-110:].replace('\n',' / ')))
def espera(pat,seg):
    t=time.time()
    while time.time()-t<seg:
        if re.search(pat,rn()): return True
        time.sleep(.3)
    print('  NO LLEGA',pat); return False
l=x=None; iso_d=BIN+r'\iso'; ses=iso_d+r'\sesion245.txt'
try:
    t=time.time()
    while 'For help, type' not in rd():
        if time.time()-t>100 or s.poll() is not None: sys.exit('SERVIDOR NO ARRANCA')
        time.sleep(.5)
    for c in ['time set 6000','weather clear','gamerule doMobSpawning false','gamerule doDaylightCycle false','gamerule keepInventory true','difficulty 1','setworldspawn 0 100 0']: cmd(c)
    open(iso_d+r'\autoconnect.txt','w').write('10.0.2.2 %d %d\n'%(port,proto)); open(ses,'w').write('0 99 3 %s\n'%('book' if fin=='book' else 'leave'))
    shutil.copy2(BIN+r'\n17-%s.xbe'%nat,iso_d+r'\default.xbe')
    iso=BIN+r'\net245.iso'
    if os.path.exists(iso): os.remove(iso)
    subprocess.run([XISO,'-c',iso_d,iso],stdout=subprocess.DEVNULL,check=True); os.remove(ses)
    l=subprocess.Popen([sys.executable,'-u',SP+r'\escuchar235.py','9998',net]); x=subprocess.Popen([r'C:\RetroXeo\emulators\xemu\xemu.exe','-dvd_path',iso]); t=time.time()
    while 'joined the game' not in rd():
        if time.time()-t>110 or x.poll() is not None: cap(x.pid,CAP+'\\%s-noentra.png'%n); sys.exit('NO ENTRA')
        time.sleep(.5)
    print(n,'entra a los %d s'%(time.time()-t)); t0=time.time(); time.sleep(5)
    # Escena: suelo, cofre con diamantes en -1 100 3 y un portal del Nether en 5..8
    for c in ['setblock %d 99 %d stone'%(a,b) for a in range(-5,10) for b in range(-2,9)]+['tp Player 0.5 101 0.5','#','gamemode 0 Player']: cmd(c) if c!='#' else time.sleep(2)
    for c in ['setblock 0 100 3 air','setblock -1 100 3 air','setblock -1 100 3 chest 2 replace {Items:[{Slot:0,id:264,Count:5,Damage:0}]}','clear Player','give Player dirt 5']: cmd(c)
    for y in range(100,105):
        for a in range(5,9): cmd('setblock %d %d 6 %s'%(a,y,'obsidian' if a in(5,8) or y in(100,104) else 'air'))
    cmd('setblock 6 101 6 fire'); cmd('tp Player 0.5 100 0.5')
    pide('testforblock 6 101 6 portal','Successfully')
    if fin=='logro':   # paso 6: aviso de logro y tormenta mandados por el servidor
        espera('sesion245.*chest-closed',90); cmd('gamerule sendCommandFeedback false')
        pide('achievement give achievement.openInventory Player','uccessfully'); time.sleep(1.5); cap(x.pid,CAP+'\\%s-1.png'%n)
        cmd('weather thunder'); time.sleep(14); cap(x.pid,CAP+'\\%s-2.png'%n); cmd('weather clear'); time.sleep(14); cap(x.pid,CAP+'\\%s-3.png'%n)
    else:
        espera('sesion245.*placed',60); pide('testforblock 0 100 3 dirt','Successfully'); cap(x.pid,CAP+'\\%s-1.png'%n)
        espera('sesion245.*broken',20); pide('testforblock 0 100 3 air','Successfully')
        espera('chest-open',25); time.sleep(.6); cap(x.pid,CAP+'\\%s-2.png'%n); espera('chest-closed',10)
        pide('testforblock -1 100 3 chest -1 {Items:[{Slot:0}]}','did not have')
        pide('effect Player 7 1 10','killed'); espera('respawn',15); time.sleep(4); cap(x.pid,CAP+'\\%s-3.png'%n)
        cmd('tp Player 6.5 101 6.5'); espera(r'dimension -1',30); time.sleep(8); cap(x.pid,CAP+'\\%s-4.png'%n)
        a=len(re.findall('respawn',rn())); pide('effect Player 7 1 10','killed'); espera(r'dimension -1[\s\S]*dimension 0',30); time.sleep(5); cap(x.pid,CAP+'\\%s-5.png'%n)
        pide('clear Player diamond','emoved|leared|cleared')
        espera('after-(lost|menu) 20' if fin=='leave' else 'after-(lost|menu) 20',max(10,215-(time.time()-t0))); cap(x.pid,CAP+'\\%s-6.png'%n)
    print('  dentro %d s; juego %s'%(time.time()-t0,'VIVO' if x.poll() is None else 'CERRADO'))
finally:
    for p in (x,l):
        if p: p.kill()
    time.sleep(1)
    try: cmd('stop'); s.wait(20)
    except Exception: s.kill()
    f.close()
    if os.path.exists(ses): os.remove(ses)
for q in rn().splitlines():
    if re.search(r'sesion245|\[?proto\]?|connection closed|cleanup|adapter=|crash|exception',q,re.I): print('  '+q[:200])

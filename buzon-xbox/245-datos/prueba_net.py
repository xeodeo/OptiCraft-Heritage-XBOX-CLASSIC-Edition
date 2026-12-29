"""Buzon 245: el juego (autotest en xemu) entra solo a cada servidor de prueba, con fotos y log.
uso (con BUILD.lock): python prueba_net.py [version...]   Cierra solo lo que abre."""
import subprocess,sys,time,os,re
ROOT=os.path.abspath(os.path.join(os.path.dirname(__file__),'..','..')); H=os.path.dirname(os.path.abspath(__file__))
XISO=sys.argv[1]; J8=ROOT+r'\servidor-1.2.5\jre8\bin\java.exe'; J25=r'C:\Program Files\Eclipse Adoptium\jdk-25.0.5.8-hotspot\bin\java.exe'
BIN=ROOT+r'\wt-1710-net\bin\xbox-autotest'; SP=ROOT+r'\buzon-xbox\scripts-claude\compilar'; CAP=ROOT+r'\buzon-xbox\245-capturas'; os.makedirs(CAP,exist_ok=True)
D=ROOT+'\\servidores-245\\'
def suelo(old=False):
    return ['setblock %d 99 %d minecraft:stone'%(x,z) for x in range(-5,6) for z in range(-1,9)]
S17=['tp Player 0.5 100 0.5','#6','time set 6000','weather clear','gamerule doMobSpawning false','gamerule doDaylightCycle false']+suelo()+['setblock 1 100 5 minecraft:anvil','setblock -1 100 5 minecraft:chest','setblock -2 100 5 minecraft:flower_pot 0 replace {Item:38,Data:4}','setblock 2 100 5 minecraft:skull 1 replace {SkullType:3,Rot:8,Owner:{Name:"Notch"}}',
'setblock -4 100 6 minecraft:acacia_stairs 2','setblock -3 100 6 minecraft:dark_oak_stairs 3','setblock 3 100 6 minecraft:stained_glass_pane 11','setblock 4 100 6 minecraft:stained_glass_pane 14','setblock -5 100 5 minecraft:double_plant 4','setblock -5 101 5 minecraft:double_plant 8','setblock 5 100 5 minecraft:packed_ice',
'summon Sheep -3 100 4 {Color:14,CustomName:"Roja",CustomNameVisible:1}','summon Sheep 3 100 4 {Color:3,Age:-24000}','summon Slime 0 100 7 {Size:2}','summon Creeper 4 100 7 {powered:1}','setblock 0 101 7 minecraft:stone','summon ItemFrame 0 101 6 {TileX:0,TileY:101,TileZ:6,Direction:2,Item:{id:264,Count:1}}',
'tp Player 0.5 100 0.5','xp 30 Player','xp 5L Player','scoreboard objectives add kills dummy Muertes','scoreboard objectives setdisplay sidebar kills','scoreboard players set Player kills 5','give Player 160 3 11','give Player 175 1 4','playsound random.levelup Player']
G=['time set 6000','give Player %s 1']
V={'1.7.10':(ROOT+r'\servidor-1.7.10-prueba','server.jar',J8,25610,5,S17),
'1.2.5':(D+'1.2.5','minecraft_server.1.2.5.jar',J8,25621,29,['time set 6000','gamemode Player 1','give Player 50 5']),
'1.5.2':(D+'1.5.2','minecraft_server.1.5.2.jar',J8,25622,61,['time set 6000','give Player 50 5']),
'1.6.4':(D+'1.6.4','minecraft_server.1.6.4.jar',J8,25623,78,['time set 6000','give Player 50 5','xp 30 Player']),
'1.8.9':(D+'1.8.9','minecraft_server.1.8.9.jar',J8,25624,47,['time set 6000','gamemode 1 Player','give Player minecraft:stained_glass_pane 3 11','give Player minecraft:double_plant 1 4']),
'1.12.2':(D+'1.12.2','paper-1.12.2-1620.jar',J8,25625,340,['time set 6000','gamemode 1 Player','give Player minecraft:stained_glass_pane 3 11','give Player minecraft:mutton 1','give Player minecraft:double_plant 1 4']),
'1.20.1':(D+'1.20.1','server.jar',J25,25626,763,['time set 6000','gamemode creative Player','give Player minecraft:blue_stained_glass_pane 3','give Player minecraft:rose_bush 1','give Player minecraft:acacia_stairs 1']),
'26.2':(D+'26.2','server.jar',J25,25627,776,['time set 6000','gamemode creative Player','give Player minecraft:blue_stained_glass_pane 3','give Player minecraft:rose_bush 1','give Player minecraft:acacia_stairs 1'])}
def cap(pid,out): subprocess.run(['powershell','-NoProfile','-ExecutionPolicy','Bypass','-File',SP+r'\cap208.ps1','-Out',out,'-XPid',str(pid)],stdout=subprocess.DEVNULL)
def una(v):
    d,jar,java,port,proto,cmds=V[v]; log=CAP+'\\%s-consola.txt'%v; net=CAP+'\\%s-xbox.txt'%v
    for f in (log,net):
        if os.path.exists(f): os.remove(f)
    open(net,'w').close()
    f=open(log,'wb'); s=subprocess.Popen([java,'-Xmx1G','-jar',jar,'nogui'],cwd=d,stdin=subprocess.PIPE,stdout=f,stderr=subprocess.STDOUT)
    rd=lambda: open(log,errors='replace').read()
    def cmd(c): s.stdin.write((c+'\n').encode()); s.stdin.flush(); time.sleep(.08)
    l=x=None
    try:
        t=time.time()
        while 'For help, type' not in rd():
            if time.time()-t>150 or s.poll() is not None: print(v,'SERVIDOR NO ARRANCA'); return
            time.sleep(1)
        open(BIN+r'\iso\autoconnect.txt','w').write('10.0.2.2 %d %d\n'%(port,proto))
        iso=BIN+r'\net245.iso'
        if os.path.exists(iso): os.remove(iso)
        subprocess.run([XISO,'-c',BIN+r'\iso',iso],stdout=subprocess.DEVNULL,check=True)
        l=subprocess.Popen([sys.executable,'-u',SP+r'\escuchar235.py','9998',net]); x=subprocess.Popen([r'C:\RetroXeo\emulators\xemu\xemu.exe','-dvd_path',iso])
        t=time.time()
        while not re.search(r'Player.{0,60}logged in|Player.{0,20}joined the game',rd()):
            if time.time()-t>200 or x.poll() is not None: print(v,'NO ENTRA en 200 s'); cap(x.pid,CAP+'\\%s-noentra.png'%v); return
            time.sleep(1)
        print(v,'entra a los %d s'%(time.time()-t)); time.sleep(12); cmd('op Player')
        if v=='1.7.10': cmd('gamemode 1 Player')
        for c in cmds:
            if c[0]=='#': time.sleep(int(c[1:]))
            else: cmd(c)
        for n in range(3): time.sleep(14); cap(x.pid,CAP+'\\%s-%d.png'%(v,n))
        time.sleep(20); r=rd(); fuera='Player lost connection' in r or 'left the game' in r
        print(v,'SE CAYO' if fuera else 'sigue dentro a los %d s'%(time.time()-t))
    finally:
        for p in (x,l):
            if p: p.kill()
        time.sleep(1)
        try: cmd('stop'); s.wait(30)
        except Exception: s.kill()
        f.close()
for v in (sys.argv[2:] or list(V)): una(v)

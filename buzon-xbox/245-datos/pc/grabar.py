"""Graba una sesion real por version en 245-pruebas/sesiones/<proto>.s2c/.ev. uso: python grabar.py [version...]. Solo servidores copia, en 127.0.0.1."""
import subprocess,sys,time,os,struct
H=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..')); R=os.path.dirname(H); P=H+'\\245-pruebas'; SES=P+'\\sesiones'; os.makedirs(SES,exist_ok=True)
J8=R+r'\servidor-1.2.5\jre8\bin\java.exe'; J25=r'C:\Program Files\Eclipse Adoptium\jdk-25.0.5.8-hotspot\bin\java.exe'; D=R+'\\servidores-245\\'
h=lambda f,*a: struct.pack('>'+f,*a).hex(); S=lambda s: h('h',len(s))+s.encode('utf-16-be').hex()
pos=lambda x,z,yaw=0: h('ddddffB',x,100,101.62,z,yaw,20,1)
o=[(9,13,pos(.5,.5))]+[(9+i*.2,13,pos(.5+i*.1,.5,i*20)) for i in range(1,8)]+[(10.8+i*.2,13,pos(1.2-i*.1,.5)) for i in range(1,8)]
o+=[(12.5,16,h('h',1)),(12.7,107,h('hhbhh',36,1,64,0,-1)),(12.8,107,h('hhbhh',37,50,5,0,-1)),(12.9,107,h('hhbhh',38,276,1,0,-1)),(13,16,h('h',0)),
(13.5,15,h('iBiB',2,99,2,1)+h('hbh',1,64,0)+h('h',-1)+'080808'),(14.2,14,h('bibib',0,2,100,2,1)),(14.4,14,h('bibib',2,2,100,2,1)),(15,18,h('ib',0,1)),(15.3,3,S('hola')),
(16,15,h('iBiB',0,100,2,1)+h('h',-1)+'080808'),(17,102,h('bhbhbh',1,0,0,1,0,-1)),(17.5,101,'01'),(18,19,h('ibi',0,1,0)),(18.5,19,h('ibi',0,2,0)),(19,11,h('ddddB',.5,100,101.62,.7,1)),(19.3,12,h('ffB',90,10,1)),(19.6,10,'01')]
open(P+'\\ord245.txt','w').write('\n'.join('%.2f %d %s'%x for x in sorted(o)))
L=lambda k: ['setblock %d 99 %d %s'%(x,z,k) for x in range(-5,6) for z in range(-5,6)]
B=['op xeobox','tp xeobox 0.5 100 0.5']; F=['time set 6000','weather rain','weather clear']
V17=['setblock 1 100 4 minecraft:anvil','setblock 0 100 2 minecraft:chest','setblock -2 100 4 minecraft:flower_pot 0 replace {Item:38,Data:4}','setblock 2 100 4 minecraft:skull 1 replace {SkullType:3,Rot:8}','setblock 3 100 4 minecraft:mob_spawner 0 replace {EntityId:Sheep}','setblock -4 100 4 minecraft:acacia_stairs 2','setblock 4 100 4 minecraft:stained_glass_pane 11','setblock -5 100 4 minecraft:double_plant 4','setblock -5 101 4 minecraft:double_plant 8','setblock -3 100 -4 minecraft:standing_sign 4 replace {Text1:"\\"hola\\""}',
'summon %s -3 100 3 {Color:14,CustomName:"Roja",CustomNameVisible:1}','summon Slime -3 100 -3 {Size:2}','summon Creeper 3 100 -1 {powered:1}','summon EntityHorse 3 100 3 {Tame:1,Type:0,Variant:3}','summon Villager 2 100 -2 {Profession:1}','summon Item 0 100 -3 {Item:{id:%s,Count:1,Damage:0}}','summon ThrownPotion 0 108 -4','summon XPOrb 0 101 0 {Value:7}','summon MinecartChest 3 100 0','summon Boat -4 100 0','summon PrimedTnt 4 104 -4 {Fuse:40}','summon ArmorStand -1 100 -3 {ShowArms:1}','summon Zombie 5 100 5 {Equipment:[{},{},{},{},{id:"minecraft:iron_helmet",Count:1}]}',
'effect xeobox %s 20 2','effect xeobox clear','xp 30 xeobox','xp 5L xeobox','playsound random.levelup %sxeobox','scoreboard objectives add kills dummy Muertes','scoreboard objectives setdisplay sidebar kills','scoreboard players set xeobox kills 5','scoreboard teams add rojo Rojos','scoreboard teams option rojo color red','scoreboard teams join rojo xeobox','gamemode 0 xeobox','gamemode 1 xeobox','give xeobox minecraft:filled_map 1 0','title xeobox title {"text":"Titulo"}','particle cloud 0 101 0 1 1 1 0.1 20','tellraw xeobox {"text":"clic","color":"red","extra":[{"translate":"tile.stone.name"},{"text":"b","bold":true}]}','fill 1 100 -5 4 101 -5 minecraft:glass','worldborder set 500','clear xeobox','tp xeobox 200 100 200','tp xeobox 0.5 100 0.5','kill @e[type=Creeper]']
def v17(e,it,ef,sn): return B+L('minecraft:stone')+F+[c%x if '%s' in c else c for c,x in ((c,e if 'summon %s' in c else it if 'id:%s' in c else ef if c.startswith('effect') else sn) for c in V17)]
VM=['setblock 0 100 2 minecraft:chest','setblock 1 100 4 minecraft:anvil','setblock 2 100 4 minecraft:player_head','setblock -2 100 4 minecraft:potted_blue_orchid','setblock -4 100 4 minecraft:acacia_stairs[facing=north]','setblock 4 100 4 minecraft:blue_stained_glass_pane','setblock -5 100 4 minecraft:rose_bush[half=lower]','setblock -3 100 -4 minecraft:oak_sign','setblock 5 100 4 minecraft:deepslate_tiles','setblock 5 101 4 minecraft:copper_block',
'summon sheep -3 100 3 {Color:14,CustomName:\'{"text":"Roja"}\',CustomNameVisible:1}','summon slime -3 100 -3 {Size:2}','summon creeper 3 100 -1 {powered:1}','summon horse 3 100 3 {Tame:1,Variant:3}','summon villager 2 100 -2','summon item 0 100 -3 {Item:{id:"minecraft:diamond_sword",Count:1b,count:1}}','summon experience_orb 0 101 0 {Value:7}','summon chest_minecart 3 100 0','summon tnt 4 104 -4 {fuse:40}','summon armor_stand -1 100 -3','summon allay 1 101 -3','summon warden 5 100 5','summon zombie 5 100 -5','summon item_display 0 102 3 {item:{id:"minecraft:stone",Count:1b,count:1}}','summon lightning_bolt 9 100 9',
'effect give xeobox minecraft:speed 20 2','effect clear xeobox','experience add xeobox 30 levels','experience add xeobox 5 points','playsound minecraft:entity.player.levelup master xeobox','scoreboard objectives add kills dummy "Muertes"','scoreboard objectives setdisplay sidebar kills','scoreboard players set xeobox kills 5','team add rojo "Rojos"','team modify rojo color red','team join rojo xeobox','bossbar add a:b "Jefe"','bossbar set a:b players xeobox','gamemode survival xeobox','gamemode creative xeobox','give xeobox minecraft:filled_map 1','title xeobox title {"text":"Titulo"}','particle minecraft:cloud 0 101 0 1 1 1 0.1 20','tellraw xeobox {"text":"clic","color":"red","extra":[{"translate":"block.minecraft.stone"},{"text":"b","bold":true}]}','fill 1 100 -5 4 101 -5 minecraft:glass','worldborder set 500','clear xeobox','tp xeobox 200 100 200','tp xeobox 0.5 100 0.5','execute in minecraft:the_nether run tp xeobox 0 100 0','execute in minecraft:overworld run tp xeobox 0.5 100 0.5','kill @e[type=creeper]']
VIEJO=['op xeobox','time set 6000','give xeobox 50 5','give xeobox 276 1','xp 30 xeobox','toggledownfall','toggledownfall','gamemode 0 xeobox','gamemode 1 xeobox','say hola']
VER={'1.7.10':(R+r'\servidor-1.7.10-prueba','server.jar',J8,25610,5,v17('Sheep','276','1','')),'1.2.5':(D+'1.2.5','minecraft_server.1.2.5.jar',J8,25621,29,['op xeobox','time set 6000','gamemode xeobox 1','give xeobox 50 5','xp xeobox 30','toggledownfall','toggledownfall','say hola']),
'1.5.2':(D+'1.5.2','minecraft_server.1.5.2.jar',J8,25622,61,VIEJO),'1.6.4':(D+'1.6.4','minecraft_server.1.6.4.jar',J8,25623,78,VIEJO),'1.8.9':(D+'1.8.9','minecraft_server.1.8.9.jar',J8,25624,47,v17('Sheep','"minecraft:diamond_sword"','1','')),
'1.12.2':(D+'1.12.2','paper-1.12.2-1620.jar',J8,25625,340,v17('sheep','"minecraft:diamond_sword"','speed','master ')),'1.20.1':(D+'1.20.1','server.jar',J25,25626,763,B+L('minecraft:stone')+F+VM),'26.2':(D+'26.2','server.jar',J25,25627,776,B+L('minecraft:stone')+F+VM)}
import shutil; shutil.copy(P+r'\pc\p_grabar.exe',P+r'\grabar-uso.exe')
for v in sys.argv[1:] or VER:
    d,jar,java,port,proto,cmds=VER[v]; log=P+'\\servidor-%s.txt'%v; f=open(log,'wb')
    s=subprocess.Popen([java,'-Xmx1G','-jar',jar,'nogui'],cwd=d,stdin=subprocess.PIPE,stdout=f,stderr=subprocess.STDOUT); rd=lambda: open(log,errors='replace').read()
    try:
        t=time.time()
        while 'For help, type' not in rd():
            if time.time()-t>150 or s.poll() is not None: print(v,'NO ARRANCA'); break
            time.sleep(1)
        else:
            # la 1.2.5 no tiene /tp a coordenadas: moverse a la plataforma la expulsa
            open(P+'\\ord245.txt','w').write('\n'.join('%.2f %d %s'%x for x in sorted(o) if proto!=29 or x[1] not in (11,13)))
            b=subprocess.Popen([P+r'\grabar-uso.exe','127.0.0.1',str(port),str(proto),'45',(SES+'\\%d%s'%(proto,os.environ.get('SUF',''))).replace('\\','/'),(P+'\\ord245.txt').replace('\\','/')],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,cwd=P+r'\datos')
            time.sleep(4)
            for i,c in enumerate(cmds):
                s.stdin.write((c+'\n').encode()); s.stdin.flush(); time.sleep(.02 if c.startswith('setblock') and 'stone' in c else .35)
            print(v,proto,b.communicate(timeout=80)[0][-900:],flush=True)
            print('   errores:',sum('nknown' in l or 'ncorrect' in l or 'nvalid' in l for l in rd().splitlines()))
    finally:
        try: s.stdin.write(b'stop\n'); s.stdin.flush(); s.wait(40)
        except Exception: s.kill()

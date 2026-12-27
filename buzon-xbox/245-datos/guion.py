import struct,subprocess,time,sys,os
from rcon import rcon
P=int(sys.argv[1]); R=int(sys.argv[2])
h=lambda f,*a: struct.pack('>'+f,*a).hex()
pos=h('ddddffB',0.5,100,101.62,0.5,0,20,1)
o=[(6,13,pos)]+[(6+i*.2,13,pos) for i in range(1,5)]
inv=[(160,3),(175,5),(164,0),(422,0),(423,0),(349,2),(38,4),(174,0),(145,0)]
for i,(a,d) in enumerate(inv): o.append((8+i*.1,107,h('hhbhh',36+i,a,1,d,-1)))
use=lambda x,y,z: h('iBiB',x,y,z,1)+h('h',-1)+'080808'
S=lambda s: h('h',len(s))+s.encode('utf-16-be').hex()
t=16
for k,(x,z) in enumerate([(1,2),(2,2),(-1,2),(-2,2),(0,2)]):   # yunque, tolva, soltador, faro, cofre
    o.append((t,15,use(x,100,z)))
    if k==0: o.append((t+.7,250,S('MC|ItemName')+h('h',4)+b'hola'.hex()))
    o.append((t+1.2,101,'%02x'%(k+1))); t+=1.6
o+=[(t,7,'V'),(t+.8,250,S('MC|TrSel')+h('hi',4,0)),(t+1.5,101,'06'),(t+2,202,h('Bff',7,0.05,0.1)),(t+2.2,18,h('ib',0,1)),(t+2.4,3,S('hola desde el bot'))]
open('ordenes.txt','w').write('\n'.join('%.2f %d %s'%x for x in sorted(o)))
b=subprocess.Popen(['./bot17.exe','127.0.0.1',str(P),'44','volcado.txt','ordenes.txt'],stdout=subprocess.PIPE,text=True)
time.sleep(4)
C=['op xeobox','tp xeobox 0.5 100 0.5','time set 6000','weather clear','gamerule doMobSpawning false']
C+=['setblock %d 99 %d minecraft:stone'%(x,z) for x in range(-4,5) for z in range(-4,5)]
C+=['setblock 1 100 2 minecraft:anvil','setblock 2 100 2 minecraft:hopper','setblock -1 100 2 minecraft:dropper','setblock -2 100 2 minecraft:beacon','setblock 0 100 2 minecraft:chest',
'setblock 4 100 4 minecraft:flower_pot 0 replace {Item:38,Data:4}','setblock 4 100 3 minecraft:skull 1 replace {SkullType:3,Rot:4,Owner:{Name:"Notch"}}','setblock 4 100 2 minecraft:mob_spawner 0 replace {EntityId:Sheep}',
'setblock 4 100 -3 minecraft:acacia_stairs 5','setblock 4 100 -2 minecraft:stained_glass_pane 11','setblock 4 100 -4 minecraft:double_plant 4','setblock 4 101 -4 minecraft:double_plant 8',
'summon Sheep -3 100 3 {Color:14,CustomName:"Roja",CustomNameVisible:1,NoAI:1}','summon Sheep -3 100 0 {Color:3,Age:-24000}','summon Slime -3 100 -3 {Size:2}','summon Creeper 3 100 -1 {powered:1}',
'summon Villager 2 100 -2 {Profession:1,Offers:{Recipes:[{buy:{id:388,Count:2},sell:{id:160,Count:4,Damage:3},maxUses:9,uses:0},{buy:{id:388,Count:1},buyB:{id:264,Count:1},sell:{id:276,Count:1},maxUses:9,uses:0}]}}',
'summon Item 0 100 -3 {Item:{id:276,Count:1,tag:{ench:[{id:16,lvl:5}],display:{Name:"Filo"}}}}','summon ItemFrame 0 101 4 {TileX:0,TileY:101,TileZ:4,Direction:2,Item:{id:264,Count:1}}',
'summon PrimedTnt 30 100 30 {Fuse:60}','summon ThrownPotion 0 108 -4 {Potion:{id:373,Count:1,Damage:16389}}','summon XPOrb 0 101 0 {Value:7}','summon MinecartCommandBlock 3 100 0','summon EnderCrystal 12 100 0',
'effect xeobox 1 20 2','effect xeobox clear','xp 30 xeobox','xp 5L xeobox','playsound random.levelup xeobox','playsound game.tnt.primed xeobox','scoreboard objectives add kills dummy Muertes','scoreboard objectives setdisplay sidebar kills','scoreboard players set xeobox kills 5',
'scoreboard teams add rojo Rojos','scoreboard teams option rojo color red','scoreboard teams join rojo xeobox','weather rain','gamemode 0 xeobox','gamemode 1 xeobox','give xeobox minecraft:filled_map 1 0',
'tellraw xeobox {"text":"clic","clickEvent":{"action":"run_command","value":"/help"}}']
for c,r in zip(C,rcon(C,R)):
    if 'setblock' in c and 'stone' in c: continue
    print(c[:70],'->',r[:110])
open('ord2.txt','w').write('3 13 '+h('ddddffB',-1.5,100,101.62,-1.5,0,0,1)+'\n5 18 '+h('ib',0,1)+'\n6 19 '+h('ibi',0,1,0)+'\n')
b2=subprocess.Popen(['./bot17.exe','127.0.0.1',str(P),'10','volcado2.txt','ord2.txt','otro'],stdout=subprocess.PIPE,text=True)
time.sleep(2); print(rcon(['tp otro -1.5 100 -1.5','give otro 276'],R))
time.sleep(5)
time.sleep(16)
for a,d in inv: print((a,d),rcon(['clear xeobox %d %d'%(328 if a==423 else a,0 if a==423 else d)],R)[0][-75:].strip())

print(b.communicate()[0])

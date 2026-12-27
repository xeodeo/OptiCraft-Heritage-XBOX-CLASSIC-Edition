"""Tramas S (servidor -> cliente) 1.7.10 validas y estropeadas: python gen17.py N semilla > tramas.txt  ("id hex")
Formato escrito aparte del codigo C++ y del adaptador, mirando src1710."""
import os,random,struct,sys,zlib,gzip
N=int(sys.argv[1]); R=random.Random(int(sys.argv[2])); P=struct.pack
F={'i':(4,'i'),'h':(2,'h'),'b':(1,'b'),'B':(1,'B'),'l':(8,'q')}
def ent(t):
    n,f=F[t]; b=8*n; s=f.islower(); lo,hi=(-(1<<b-1),(1<<b-1)-1) if s else (0,(1<<b)-1)
    return P('>'+f,R.choice([0,1,2,5,R.randint(0,100),R.randint(lo,hi),lo,hi]))
def v(x):
    x&=0xffffffff; o=b''
    while x>127: o+=bytes([x&127|128]); x>>=7
    return o+bytes([x])
def s(m,t=None):
    if t is None: t=''.join(R.choice('abcXYZ 09_.\u00a7\u00e9\u20ac') for _ in range(R.choice([0,1,min(m,8),min(m,40)])))
    b=t.encode(); return v(len(b))+b
def nbt(): return gzip.compress(b'\x0a\0\0\x08\0\x01a'+P('>h',3)+b'hey\x02\0\x01n\0\x05\0',mtime=0)
IDS=[1,3,5,35,54,160,170,175,256,276,351,358,373,383,387,408,417,422,2256,2267]
def pila():
    if R.random()<.3: return P('>h',-1)
    n=nbt() if R.random()<.3 else None
    return P('>hbh',R.choice(IDS),R.randint(1,64),R.randint(0,15))+(P('>h',len(n))+n if n else P('>h',-1))
def meta():
    o=b''
    for k in R.sample(range(2,30),R.randint(0,5)):
        t=R.randint(0,6); o+=bytes([t<<5|k])+[lambda:ent('b'),lambda:ent('h'),lambda:ent('i'),lambda:P('>f',R.uniform(-50,50)),lambda:s(60),pila,lambda:ent('i')*3][t]()
    return o+b'\x7f'
f=lambda: P('>f',R.choice([0,1,.5,R.uniform(-1000,1000)])); d=lambda: P('>d',R.uniform(-1e4,1e4)); bo=lambda: bytes([R.randint(0,1)]); vi=lambda: v(R.choice([0,1,127,128,300,R.randint(0,2**31-1),-1])); blo=lambda: v(R.choice([0,1,35,95,159,160,174,175,150,4000]))
i,h,b,B,l=[(lambda t:lambda:ent(t))(t) for t in 'ihbBl']
def rep(n,g): return b''.join(g() for _ in range(n))
def col(n,sky): m=[(R.getrandbits(16)&R.getrandbits(16),0) for _ in range(n)]; return m,b''.join(bytes(R.choices([0,1,2,3,35],k=bin(a).count('1')*(10240 if sky else 8192)))+bytes(R.choices(range(24),k=256)) for a,_ in m)
def s21():
    if R.random()<.3: z=zlib.compress(bytes(256)); return i()+i()+b'\x01'+P('>HHi',0,0,len(z))+z
    m,dt=col(1,True); z=zlib.compress(dt,1); return P('>ii',R.randint(-99,99),R.randint(-99,99))+b'\x01'+P('>HHi',m[0][0],0,len(z))+z
def s26():
    n=R.randint(1,4); y=R.randint(0,1); m,dt=col(n,y); z=zlib.compress(dt,1); return P('>hi',n,len(z))+bytes([y])+z+b''.join(P('>iiHH',R.randint(-99,99),R.randint(-99,99),a,c) for a,c in m)
def s22(): n=R.randint(1,20); return i()+i()+P('>hi',n,n*4)+b''.join(P('>HH',R.getrandbits(16),R.choice([0,1,35,95,160,175])<<4|R.randint(0,15)) for _ in range(n))
def cn(fm,n,g): return P('>'+fm,n)+rep(n,g)
def s3c():
    a=R.randint(0,1); return s(16)+bytes([a])+(b'' if a==1 else s(16)+i())
def s3e():
    m=R.randint(0,4); return s(16)+bytes([m])+(s(32)+s(16)+s(16)+b() if m in(0,2) else b'')+(cn('h',R.randint(0,4),lambda:s(40)) if m in(0,3,4) else b'')
def s2d():
    t=R.randint(0,12); return B()+bytes([t])+s(32)+B()+bo()+(i() if t==11 else b'')
def s0e(): q=R.choice([-1,0,1,5,300]); return vi()+bytes([R.choice([1,2,10,50,51,60,61,62,63,64,65,66,70,71,72,73,75,76,77,90])])+i()*3+b()+b()+P('>i',q)+(h()+h()+h() if q>0 else b'')
G={0:i,1:lambda:i()+bytes([R.choice([0,1,2,8,9])])+R.choice([b'\0',b'\1',b'\xff'])+bytes([R.randint(0,3),R.randint(0,255)])+s(16,R.choice(['default','flat','largeBiomes','amplified','default_1_1','raro'])),
2:lambda:s(99,'{"text":"%s"}'%R.choice(['hola','a\u00f1o','\u00a7crojo'])),3:lambda:l()+l(),4:lambda:i()+h()+pila(),5:lambda:i()+i()+i(),6:lambda:f()+h()+f(),7:lambda:R.choice([b'\0\0\0\0',b'\0\0\0\1',b'\xff\xff\xff\xff'])+bytes([R.randint(0,3),R.randint(0,2)])+s(16,R.choice(['default','flat','amplified','otro'])),
8:lambda:d()+d()+d()+f()+f()+bo(),9:b,10:lambda:i()*2+B()+i(),11:lambda:vi()+bytes([R.randint(0,7)]),12:lambda:vi()+s(36,'%08x-0000-4000-8000-%012x'%(R.getrandbits(32),R.getrandbits(48)))+s(16)+(lambda n:v(n)+rep(n,lambda:s(20,'textures')+s(300)+s(300)))(R.randint(0,2))+i()+i()+i()+b()+b()+P('>h',R.choice([0,1,276,35]))+meta(),
13:lambda:i()+i(),14:s0e,15:lambda:vi()+bytes([R.choice([50,51,52,54,55,65,90,91,92,93,95,100,120])])+i()*3+b()*3+h()+h()+h()+meta(),16:lambda:vi()+s(13)+i()*3+i(),17:lambda:vi()+i()+i()+i()+h(),18:lambda:i()+h()+h()+h(),19:lambda:cn('B',R.randint(0,127),i),20:i,21:lambda:i()+b()+b()+b(),22:lambda:i()+b()+b(),23:lambda:i()+b()+b()+b()+b()+b(),24:lambda:i()+i()+i()+i()+b()+b(),25:lambda:i()+b(),26:lambda:i()+b(),27:lambda:i()+i()+bo(),28:lambda:i()+meta(),29:lambda:i()+b()+b()+h(),30:lambda:i()+B(),31:lambda:f()+h()+h(),
32:lambda:i()+cn('i',R.randint(0,5),lambda:s(64,R.choice(['generic.maxHealth','generic.movementSpeed','horse.jumpStrength','otro.mod']))+d()+cn('h',R.randint(0,3),lambda:l()+l()+d()+bytes([R.randint(0,2)]))),33:s21,34:s22,35:lambda:i()+B()+i()+blo()+B(),36:lambda:i()+h()+i()+B()+B()+blo(),37:lambda:vi()+i()+i()+i()+B(),38:s26,39:lambda:f()+f()+f()+f()+cn('i',R.randint(0,30),lambda:b()+b()+b())+f()+f()+f(),40:lambda:R.choice([P('>i',2001),i()])+i()+B()+i()+P('>i',R.choice([1,35|14<<12,95|3<<12,175]))+bo(),41:lambda:s(99,R.choice(['random.pop','game.player.hurt','game.tnt.primed','step.grass','mob.villager.idle','game.hostile.swim.splash']))+i()+i()+i()+f()+B(),
42:lambda:s(64,R.choice(['flame','blockcrack_35_4','iconcrack_276','iconcrack_351_4','blockdust_1_0','cloud']))+rep(7,f)+i(),43:lambda:bytes([R.randint(0,8)])+f(),44:lambda:vi()+b()+i()+i()+i(),45:s2d,46:B,47:lambda:b()+h()+pila(),48:lambda:B()+cn('h',R.randint(0,50),pila),49:lambda:B()+h()+h(),50:lambda:B()+h()+bo(),51:lambda:i()+h()+i()+rep(4,lambda:s(15)),52:lambda:vi()+(lambda n:P('>H',n)+bytes(R.choices(range(256),k=n)))(R.choice([0,3,131,40000])),
53:lambda:i()+h()+i()+B()+(lambda n:P('>h',len(n))+n)(nbt()),54:lambda:i()+i()+i(),55:lambda:(lambda n:v(n)+rep(n,lambda:s(40)+vi()))(R.randint(0,5)),56:lambda:s(16)+bo()+h(),57:lambda:bytes([R.randint(0,15)])+f()+f(),58:lambda:(lambda n:v(n)+rep(n,lambda:s(40)))(R.randint(0,5)),59:lambda:s(16)+s(32)+bytes([R.randint(0,2)]),60:s3c,61:lambda:b()+s(16),62:s3e,63:lambda:s(20)+(lambda n:P('>H',n)+bytes(R.choices(range(256),k=n)))(R.choice([0,3,200]))}
if 'VALIDAS' in os.environ: fr=v(2)+s(36,'u')+s(16,'xeobox'); sys.stdout.buffer.write(v(len(fr))+fr)
for k in range(N):
    q=k%64 if k%64 in G else R.randrange(64); x=bytearray(G[q]())
    if len(x)>9000 and R.random()<.8: continue
    m=0 if 'VALIDAS' in os.environ or 'SANAS' in os.environ else R.random() # SANAS=1: sin estropear. VALIDAS=1: ademas como sesion .s2c en vez de texto
    if m>.6 and x:
        if m>.9: del x[R.randrange(len(x)+1):]
        elif m>.8: x+=bytes(R.choices([0,1,127,255],k=R.randint(1,4)))
        else:
            for _ in range(R.randint(1,3)): x[R.randrange(min(len(x),60))]=R.choice([0,1,127,128,255,R.randrange(256)])
    if m and R.random()<.01: q=R.randint(64,200)
    if m: print(q,x.hex() or '-')
    elif 'VALIDAS' in os.environ: fr=v(q)+x; sys.stdout.buffer.write(v(len(fr))+fr)
    else: print(q,x.hex() or '-')

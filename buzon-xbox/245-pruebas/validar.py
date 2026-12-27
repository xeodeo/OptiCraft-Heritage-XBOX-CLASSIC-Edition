# Lee el volcado del bot con los formatos de la 1.6.4 (dialecto 78) y sus limites de cadena.
import struct,sys,collections,gzip
class R:
    def __init__(s,b): s.b=b; s.o=0
    def t(s,f): v=struct.unpack_from('>'+f,s.b,s.o); s.o+=struct.calcsize('>'+f); return v if len(v)>1 else v[0]
    def raw(s,n):
        assert s.o+n<=len(s.b); v=s.b[s.o:s.o+n]; s.o+=n; return v
    def st(s,m):
        n=s.t('h'); assert 0<=n<=m,('cadena',n,m); return s.raw(2*n).decode('utf-16-be')
    def item(s):
        i=s.t('h')
        if i<0: return None
        c,d,n=s.t('bhh'); nb=s.raw(n) if n>0 else b''
        if nb: gzip.decompress(nb)
        return (i,c,d,n)
    def meta(s):
        r={}
        while True:
            k=s.t('B')
            if k==127: return r
            ty,ix=k>>5,k&31
            r[ix]=[lambda:s.t('b'),lambda:s.t('h'),lambda:s.t('i'),lambda:round(s.t('f'),3),lambda:s.st(64),s.item,lambda:s.t('iii')][ty]()
def attrs(r):
    e,n=r.t('ii'); out=[]
    for _ in range(n):
        nm=r.st(64); v=r.t('d'); m=r.t('h')
        for _ in range(m): r.t('qqdb')
        out.append((nm,round(v,4),m))
    return e,out
def tm(r):
    a=[r.st(16),r.t('b')]
    if a[1] in(0,2): a+=[r.st(32),r.st(16),r.st(16),r.t('b')]
    if a[1] in(0,3,4): a.append([r.st(16) for _ in range(r.t('h'))])
    return a
def expl(r):
    a=r.t('dddfi'); r.raw(3*a[4]); return a,r.t('fff')
def pay(r):
    ch=r.st(20); d=R(r.raw(r.t('h'))); out=[ch]
    if ch=='MC|TrList':
        w,n=d.t('iB'); out.append(w)
        for _ in range(n):
            a,b=d.item(),d.item(); c=d.item() if d.t('B') else None; out.append((a,b,c,d.t('B')))
        assert d.o==len(d.b)
    return out
F={0:'i',4:'qq',6:'iii',8:'fhf',13:'ddddffB',16:'h',17:'ibiBi',18:'ib',22:'ii',26:'iiiih',28:'ihhh',30:'i',31:'ibbb',32:'ibb',33:'ibbbbb',34:'iiiibb',35:'ib',38:'ib',39:'iiB',41:'ibbh',42:'ib',43:'fhh',53:'iBiHB',54:'ihiBBH',55:'iiiiB',61:'iiBiiB',70:'bb',71:'ibiii',101:'b',105:'bhh',106:'bhB',133:'biii',202:'Bff',252:'hh'}
def veh(r):
    a=r.t('ibiiibbi'); return a+(r.t('hhh') if a[7]>0 else ())
def sc(r):
    a=[r.st(16),r.t('b')]
    if a[1]!=1: a+=[r.st(16),r.t('i')]
    return a
G={1:lambda r:(r.t('i'),r.st(16),r.t('bbbBB')),3:lambda r:r.st(32767),5:lambda r:(r.t('ih'),r.item()),9:lambda r:(r.t('ibbh'),r.st(16)),
20:lambda r:(r.t('i'),r.st(16),r.t('iiibbh'),r.meta()),23:veh,24:lambda r:(r.t('iBiiibbbhhh'),r.meta()),25:lambda r:(r.t('i'),r.st(13),r.t('iiii')),
29:lambda r:[r.t('i') for _ in range(r.t('B'))],40:lambda r:(r.t('i'),r.meta()),44:attrs,52:lambda r:(lambda h:(h,len(r.raw(h[3]))))(r.t('iihi')),60:expl,
62:lambda r:(r.st(256),r.t('iiifB')),63:lambda r:(r.st(64),r.t('fffffffi')),100:lambda r:(r.t('Bb'),r.st(32),r.t('BB')),103:lambda r:(r.t('bh'),r.item()),
104:lambda r:(r.t('b'),[r.item() for _ in range(r.t('h'))]),130:lambda r:(r.t('ihi'),[r.st(15) for _ in range(4)]),131:lambda r:(r.t('hh'),len(r.raw(r.t('H')))),
132:lambda r:(r.t('ihib'),len(gzip.decompress(r.raw(r.t('h'))))),201:lambda r:(r.st(16),r.t('Bh')),206:lambda r:(r.st(16),r.st(32),r.t('b')),207:sc,208:lambda r:(r.t('b'),r.st(16)),209:tm,250:pay,255:lambda r:r.st(256)}
cnt=collections.Counter(); bad=0; show=set(map(int,sys.argv[2].split(','))) if len(sys.argv)>2 else set(); seen=collections.Counter()
for l in open(sys.argv[1]):
    p=l.split(); i=int(p[0]); cnt[i]+=1
    if i==51: continue
    r=R(bytes.fromhex(p[1] if len(p)>1 else ''))
    try:
        v=r.t(F[i]) if i in F else G[i](r); assert r.o==len(r.b),('sobran',len(r.b)-r.o)
        if i in show and seen[i]<900: seen[i]+=1; print(i,v)
    except Exception as e: bad+=1; print('MAL',i,repr(e),l[:120])
print(sum(cnt.values()),'paquetes,',len(cnt),'tipos,',bad,'mal'); print(dict(sorted(cnt.items())))

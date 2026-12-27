import sys,re
def load(p):
    ch={}; gh={}; eh={}; spikes=[]; meta=[]
    for l in open(p,errors='replace'):
        m=re.search(r'gentest\] chunk (-?\d+) (-?\d+) (-?\d+) blocks (\w+) light (\w+)',l)
        if m: ch[(m[1],m[2],m[3])]=(m[4],m[5]); continue
        m=re.search(r'genhash\] end (-?\d+) (-?\d+) (\w+)',l)
        if m: eh[(m[1],m[2])]=m[3]; continue
        m=re.search(r'genhash\] (-?\d+) (-?\d+) (\w+)',l)
        if m: gh[(m[1],m[2])]=m[3]; continue
        if 'end spike try' in l: spikes.append(l.split('try')[1].strip())
        m=re.search(r'gentest\] seed \S+ (spawn|stronghold|village) (.*)',l)
        if m: meta.append(m[1]+' '+m[2].strip())
    return ch,gh,eh,spikes,meta
a=load(sys.argv[1]); b=load(sys.argv[2])
for dim in ('0','-1','1'):
    ka=[k for k in a[0] if k[0]==dim]; kb=set(k for k in b[0] if k[0]==dim)
    common=[k for k in ka if k in kb]
    db=[k for k in common if a[0][k][0]!=b[0][k][0]]; dl=[k for k in common if a[0][k][1]!=b[0][k][1]]
    print('dim',dim,'chunks',len(ka),len(kb),'common',len(common),'blocks diff',len(db),'light diff',len(dl), db[:5])
g=[k for k in a[1] if k in b[1]]; print('terrain hashes common',len(g),'diff',sum(a[1][k]!=b[1][k] for k in g))
e=[k for k in a[2] if k in b[2]]; print('end terrain common',len(e),'diff',sum(a[2][k]!=b[2][k] for k in e))
print('spikes a',len(a[3]),'b',len(b[3]),'same' if a[3]==b[3] else 'DIFFERENT')
print('meta same' if a[4]==b[4] else ('meta DIFF',a[4],b[4]), a[4])

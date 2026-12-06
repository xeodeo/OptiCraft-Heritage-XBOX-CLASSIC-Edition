# Phase 4 memory measure: decoded size of the 1.16.5 structure templates touched per chunk,
# from NetherStructDump output. Usage: structmem.py <structures dir> st*.txt
import gzip,glob,os,re,sys,collections
sys.path.insert(0,os.path.dirname(__file__))
from nbtstat import load
base=sys.argv[1]
T={}
for p in glob.glob(base+'/**/*.nbt',recursive=True):
    raw=gzip.open(p).read(); d=load(p)
    pal=d.get('palette') or d['palettes'][0]; b=d['blocks']
    be=sum(len(str(x.get('nbt','')))  for x in b if 'nbt' in x)
    jig=sum(1 for x in b if pal[x['state']]['Name']=='minecraft:jigsaw')
    name='minecraft:'+os.path.relpath(p,base).replace(os.sep,'/')[:-4]
    # compact decoded: 8 B per block + 8 B per palette state + block-entity text
    T[name]=dict(gz=os.path.getsize(p),raw=len(raw),blocks=len(b),pal=len(pal),dec=len(b)*8+len(pal)*8+be,jig=jig)
def tmpl(line):
    m=re.search(r'Left\[([^\]]+)\]',line); return m.group(1) if m else None
def box(line):
    m=re.search(r'x0=(-?\d+), y0=(-?\d+), z0=(-?\d+), x1=(-?\d+), y1=(-?\d+), z1=(-?\d+)',line); return tuple(map(int,m.groups()))
worst=(0,None); worstraw=(0,None); per_start_all=0; maxpieces=0
for f in sys.argv[2:]:
    starts=collections.defaultdict(list)
    for l in open(f):
        if not l.startswith('PIECE'): continue
        w=l.split(); starts[(w[1],w[2],w[3])].append((tmpl(l),box(l)))
    for k,ps in starts.items():
        maxpieces=max(maxpieces,len(ps))
        alltm={t for t,_ in ps if t in T}
        per_start_all=max(per_start_all,sum(T[t]['dec'] for t in alltm))
        chunks=collections.defaultdict(set)
        for t,b in ps:
            if t not in T: continue
            for cx in range(b[0]>>4,(b[3]>>4)+1):
                for cz in range(b[2]>>4,(b[5]>>4)+1): chunks[(cx,cz)].add(t)
        for c,ts in chunks.items():
            m=sum(T[t]['dec'] for t in ts); r=sum(T[t]['raw'] for t in ts)
            if m>worst[0]: worst=(m,(k,c,len(ts)))
            if r>worstraw[0]: worstraw=(r,(k,c,len(ts)))
big=max(T.items(),key=lambda kv:kv[1]['dec'])
print('templates',len(T),'gz total',sum(v['gz'] for v in T.values()),'raw total',sum(v['raw'] for v in T.values()),'decoded total',sum(v['dec'] for v in T.values()))
print('biggest template',big[0],big[1])
print('peak per chunk (decoded, distinct templates of the pieces touching it):',worst)
print('peak per chunk (inflated nbt):',worstraw)
print('all templates of one start decoded (worst start):',per_start_all,'max pieces in a start:',maxpieces)

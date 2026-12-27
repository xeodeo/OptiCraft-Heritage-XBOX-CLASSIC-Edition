import sys,re,collections
def load(p):
    acc=collections.defaultdict(list)
    for l in open(p,errors='replace'):
        m=re.search(r'gentest\] (gen|pop|dec) 0 \S+ \S+ (?:chunks=\d+ |populates=\d+ )?per \w+: (.*)',l)
        if not m: continue
        for k,v in re.findall(r'(\w+)=([\d.]+)',m[2]):
            acc[m[1]+'.'+k].append(float(v))
    return {k:sum(v)/len(v) for k,v in acc.items()}
files=sys.argv[1:]
res=[load(f) for f in files]
keys=list(res[0].keys())
for k in keys: print('%-16s'%k, '  '.join('%7.2f'%r.get(k,0) for r in res))
for r in res:
    g=sum(v for k,v in r.items() if k.startswith('gen.')); p=sum(v for k,v in r.items() if k.startswith('pop.'))
    print('gen total %.2f  pop total %.2f'%(g,p))

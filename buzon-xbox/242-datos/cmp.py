"""cmp.py <dirA|log> <dirB|log>: compares every [gentest] chunk hash (blocks+metadata, and light+height) and the RNG
checkpoints of every populate ([genck]) between two builds, and averages the phase times."""
import sys,re,os,glob
def logs(p): return {os.path.basename(f):f for f in glob.glob(p+'/*.log')} if os.path.isdir(p) else {'x':p}
A,B=logs(sys.argv[1]),logs(sys.argv[2])
tot=bd=ld=ck=ckd=miss=0; T=[{},{}]
for k in sorted(set(A)&set(B)):
    d=[]
    for i,f in enumerate((A[k],B[k])):
        c={};q={}
        for l in open(f,errors='replace'):
            # after this the spawn area streams in from the worker: its populate order depends on the clock in any build
            if '[gentest] done' in l: break
            m=re.search(r'\[gentest\] chunk (\S+ \S+) blocks (\w+) light (\w+)',l)
            if m: c[m[1]]=(m[2],m[3]);continue
            m=re.search(r'\[genck\] ck (\S+ \S+) (.*)',l)
            if m: q[m[1]]=m[2].strip();continue
            m=re.search(r'\[gentest\] (gen|pop|dec) (\S+ \S+) per \w+: (.*)',l)
            if m:
                for n,v in re.findall(r'(\w+)=([\d.]+)',m[3]): T[i].setdefault(m[1]+'.'+n,[]).append(float(v))
        d.append((c,q))
    (ca,qa),(cb,qb)=d
    miss+=len(set(ca)^set(cb))
    for x in set(ca)&set(cb):
        tot+=1; bd+=ca[x][0]!=cb[x][0]; ld+=ca[x][1]!=cb[x][1]
        if ca[x][0]!=cb[x][0]: print('BLOQUES DISTINTOS',k,x)
    for x in set(qa)&set(qb): ck+=1; ckd+=qa[x]!=qb[x]
print(f'chunks {tot} bloques distintos {bd} luz/altura distinta {ld} sin pareja {miss}; populates {ck} con RNG distinto {ckd}')
for n in T[0]:
    a=sum(T[0][n])/len(T[0][n]); b=sum(T[1].get(n,[0]))/max(1,len(T[1].get(n,[0])))
    print(f'  {n:14s} {a:7.2f} -> {b:7.2f} ms')

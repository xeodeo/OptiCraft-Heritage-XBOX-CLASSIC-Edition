# For each non-merge commit of a branch, how many of its added code lines exist in the other trees.
import subprocess,os,re,sys,collections
R=r"C:\Users\xeodeo\Desktop\Minecraft en xboox clasico"
W={'125':'wt-opti30','152':'wt-xbox-igualada','164':'wt-164','1710':'wt-1710'}
def git(w,*a): return subprocess.run(['git','-C',os.path.join(R,W[w]),*a],capture_output=True).stdout.decode('utf-8','replace')
def norm(s): return re.sub(r'\s+','',s)
def tree(w):
    d=collections.defaultdict(set); al=set()
    for b,_,fs in os.walk(os.path.join(R,W[w],'src')):
        for f in fs:
            if f.endswith(('.cpp','.h','.inc','.c')):
                t={norm(l) for l in open(os.path.join(b,f),encoding='utf-8',errors='replace')}
                d[f]|=t; al|=t
    d['*']=al; return d
T={w:tree(w) for w in W}
def commits(src):
    out=git(src,'log','--no-merges','--since=2026-09-18','--format=@@C %h|%ad|%s','--date=format:%d-%m','-p','-U0','--','src')
    c=None; L=[]
    for l in out.split('\n'):
        if l.startswith('@@C '):
            c=[l[4:],[],set()]; L.append(c)
        elif l.startswith('+++ '): cur=os.path.basename(l[4:].strip())
        elif c and l.startswith('+'):
            n=norm(l[1:])
            if len(n)>=14 and not n.startswith(('//','*','/*','#include')): c[1].append((cur,n))
    return L

import json
for src in W:
    for h,ls,_ in commits(src):
        by=collections.defaultdict(list)
        for f,n in ls:
            if n in T[src][f]: by[f].append(n)
        for f,own in by.items():
            if len(own)<3: continue
            r={t:100*sum(n not in T[t]['*'] for n in own)//len(own) for t in W if t!=src}
            if max(r.values())>=40: print(src,'|',h,'|',f,'|',len(own),'|',' '.join(f'{k}:-{v}%' for k,v in r.items()))

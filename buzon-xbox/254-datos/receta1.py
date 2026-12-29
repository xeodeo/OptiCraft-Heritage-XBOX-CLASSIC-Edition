import sys,struct,json,hashlib,os,io,zipfile,collections,glob,subprocess,tempfile
from concurrent.futures import ThreadPoolExecutor
from PIL import Image
L,A,W,OUT=sys.argv[1:5]; M=W+'/mcp-diff'
sh=lambda b:hashlib.sha1(b).hexdigest()
def pak(p):
    f=open(p,'rb'); m,v,c,t,no,nb,al,_=struct.unpack('>4sIIIIIII',f.read(32)); f.seek(t); es=[struct.unpack('>IIII',f.read(16)) for _ in range(c)]
    f.seek(no); names=f.read(nb)
    for h,n,o,s in es:
        e=names.index(b'\0',n); f.seek(o); yield names[n:e].decode(),f.read(s)
raw={}; imgs={}; tiles=set(); langs=set(); oggs={}
def feed(k,n,b):
    raw.setdefault(sh(b),k+':'+n)
    if n.endswith('.png'):
        try: im=Image.open(io.BytesIO(b)).convert('RGBA')
        except Exception: return
        imgs.setdefault((im.size,sh(im.tobytes())),k+':'+n)
        w,h=im.size
        if w<=512 and h<=1024:
            for y in range(0,h-15,16):
                for x in range(0,w-15,16): tiles.add(im.crop((x,y,x+16,y+16)).tobytes())
    elif n.endswith('.lang') or '/lang/' in n:
        for l in b.decode('utf-8','replace').splitlines(): langs.add(l.split('=',1)[-1].strip())
    elif n.endswith('.ogg'): oggs[sh(b)]=b
for k,j in (('1.2.5','v125/jars/minecraft.jar'),('1.7.10','v1710/jars/minecraft.jar'),('1.16.5','v1165/client.jar'),('26.3','v263/client.jar'),('choco','chococraft-1710/ChocoCraft-4.1.5.jar')):
    Z=zipfile.ZipFile(M+'/'+j)
    for n in Z.namelist():
        if n.endswith(('.png','.lang','.txt','.ogg','.properties','.json')) and not (n.endswith('.json') and 'lang' not in n): feed(k,n,Z.read(n))
for k,d in (('1.5.2','src152'),('1.6.4','src164')):
    for r,_,fs in os.walk(M+'/'+d):
        for f in fs:
            if f.endswith(('.png','.lang','.txt')): feed(k,os.path.relpath(os.path.join(r,f),M+'/'+d),open(os.path.join(r,f),'rb').read())
for r,_,fs in os.walk(A+'/objects'):
    for f in fs:
        b=open(os.path.join(r,f),'rb').read()
        if b[:4]==b'OggS': raw.setdefault(f,'obj'); oggs[f]=b
        elif len(b)<2000000 and b'=' in b[:3000] and b[:1]!=b'\x89': feed('obj',f+'.lang',b)
ns=0
for r,_,fs in os.walk(M+'/v1165/sounds'):
    for f in fs:
        b=open(os.path.join(r,f),'rb').read()
        if b[:4]==b'OggS': oggs[sh(b)]=b; raw.setdefault(sh(b),'obj1165'); ns+=1
nether=W+'/wt-xbox-igualada/data/resources/sound1165'
print('ogg oficiales',len(oggs),'de 1165',ns,flush=True)
exe=W+'/wt-xbox-igualada/tools/pcm_sfx/pcm_sfx.exe'; T=tempfile.mkdtemp(dir=os.path.dirname(OUT)); pcm={}
def conv(it):
    h,b=it
    if len(b)>900000: return
    i=f'{T}/{h}.ogg'; o=f'{T}/{h}.p'; open(i,'wb').write(b)
    if subprocess.run([exe,i,o]).returncode==0: pcm[sh(open(o,'rb').read())]=h; os.remove(o)
    os.remove(i)
with ThreadPoolExecutor(4) as ex: list(ex.map(conv,oggs.items()))
os.rmdir(T); print('pcm',len(pcm),flush=True)
res={}
for v in ('1.2.5','1.5.2','1.6.4','1.7.10','NF'):
    p=f'{L}/{v}/assets.pak' if v!='NF' else L+'/1.7.10/newfeatures.pak'
    C=collections.Counter();S=collections.Counter(); rest=[]
    for n,b in pak(p):
        h=sh(b); k=None
        if h in raw: k='copia'
        elif h in pcm: k='sonido decodificado'
        elif n.endswith('.png'):
            im=Image.open(io.BytesIO(b)).convert('RGBA')
            if (im.size,sh(im.tobytes())) in imgs: k='imagen igual'
            elif im.size[0]%16==0 and im.size[1]%16==0:
                t=o=0
                for y in range(0,im.size[1],16):
                    for x in range(0,im.size[0],16):
                        q=im.crop((x,y,x+16,y+16)).tobytes()
                        if any(q[3::4]): t+=1; o+=q in tiles
                if t and t==o: k='armada con casillas'
                else: n+=f' [{o}/{t} casillas]'
        elif n.endswith('.lang'):
            ls=[l for l in b.decode('utf-8','replace').splitlines() if '=' in l]; o=sum(l.split('=',1)[1].strip() in langs for l in ls)
            k='idioma'; C['lineas idioma']+=len(ls); C['lineas idioma nuestras']+=len(ls)-o
        if k is None: k='RESTO'; rest.append((n,len(b)))
        C[k]+=1; S[k]+=len(b)
    print('=====',v); 
    for k in C: print('  ',k,C[k],round(S[k]/1048576,2) if k in S else '')
    g=collections.defaultdict(lambda:[0,0,[]])
    for n,s in rest:
        a=n.split(' ')[0]; q='/'.join(os.path.dirname(a).split('/')[:3]); g[q][0]+=1; g[q][1]+=s; g[q][2].append(os.path.basename(n))
    for q,x in sorted(g.items(),key=lambda x:-x[1][1]): print('     ',q,x[0],round(x[1]/1048576,2),x[2][:7])

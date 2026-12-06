import gzip,struct,sys,os,glob
def rd(f,t):
    if t==1: return struct.unpack('>b',f.read(1))[0]
    if t==2: return struct.unpack('>h',f.read(2))[0]
    if t==3: return struct.unpack('>i',f.read(4))[0]
    if t==4: return struct.unpack('>q',f.read(8))[0]
    if t==5: return struct.unpack('>f',f.read(4))[0]
    if t==6: return struct.unpack('>d',f.read(8))[0]
    if t==7: n=rd(f,3); return f.read(n)
    if t==8: n=struct.unpack('>H',f.read(2))[0]; return f.read(n).decode('utf-8','replace')
    if t==9:
        et=rd(f,1); n=rd(f,3); return [rd(f,et) for _ in range(n)]
    if t==10:
        d={}
        while True:
            tt=rd(f,1)
            if tt==0: return d
            nl=struct.unpack('>H',f.read(2))[0]; name=f.read(nl).decode('utf-8','replace'); d[name]=rd(f,tt)
    if t==11: n=rd(f,3); return [rd(f,3) for _ in range(n)]
    if t==12: n=rd(f,3); return [rd(f,4) for _ in range(n)]
import io
def load(p):
    f=io.BytesIO(gzip.open(p).read()); t=rd(f,1); nl=struct.unpack('>H',f.read(2))[0]; f.read(nl); return rd(f,t)
tot=dict(files=0,blocks=0,nonvoid=0,be=0,pal=0,vol=0,gz=0)
big=[]
for p in sorted(glob.glob(sys.argv[1]+'/**/*.nbt',recursive=True)):
    d=load(p); pal=d.get('palette') or (d.get('palettes') or [[]])[0]
    blocks=d['blocks']; names=[x['Name'] for x in pal]
    nv=sum(1 for b in blocks if names[b['state']]!='minecraft:structure_void')
    be=sum(1 for b in blocks if 'nbt' in b)
    sz=d['size']; vol=sz[0]*sz[1]*sz[2]
    tot['files']+=1; tot['blocks']+=len(blocks); tot['nonvoid']+=nv; tot['be']+=be; tot['pal']+=len(pal); tot['vol']+=vol; tot['gz']+=os.path.getsize(p)
    big.append((len(blocks),vol,sz,len(pal),os.path.relpath(p,sys.argv[1])))
print(tot); big.sort(reverse=True); [print(b) for b in big[:8]]

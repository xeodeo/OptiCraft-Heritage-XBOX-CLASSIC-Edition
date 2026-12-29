import sys,struct,json,hashlib,os,io,zipfile,collections,glob
from PIL import Image
L,A,W=sys.argv[1:4]; M=W+'/mcp-diff'
def pak(p):
    f=open(p,'rb'); m,v,c,t,no,nb,al,_=struct.unpack('>4sIIIIIII',f.read(32)); f.seek(t); es=[struct.unpack('>IIII',f.read(16)) for _ in range(c)]
    f.seek(no); names=f.read(nb)
    for h,n,o,s in es:
        e=names.index(b'\0',n); f.seek(o); yield names[n:e].decode(),f.read(s)
P=dict(pak(L+'/1.7.10/assets.pak'))
c=collections.Counter(b[:4] for n,b in P.items() if n.endswith('.ogg')); print('cabeceras ogg',c)
# chococraft
ch={n:b for n,b in P.items() if '/chococraft/' in n}
jars=glob.glob(M+'/chococraft-1710/**/*.jar',recursive=True); print('jars choco',jars)
H=set(); 
for d in (M+'/chococraft-1710',M+'/chococraft4-ref'):
    s=set()
    for r,_,fs in os.walk(d):
        for f in fs:
            if f.endswith(('.png','.ogg')): s.add(hashlib.sha1(open(os.path.join(r,f),'rb').read()).digest())
    for j in glob.glob(d+'/**/*.jar',recursive=True):
        z=zipfile.ZipFile(j); s|={hashlib.sha1(z.read(n)).digest() for n in z.namelist() if n.endswith(('.png','.ogg'))}
    print(os.path.basename(d),'iguales',sum(hashlib.sha1(b).digest() in s for b in ch.values()),'de',len(ch))
# tiles
tiles={}
def addimg(k,im):
    im=im.convert('RGBA'); w,h=im.size
    for y in range(0,h-15,16):
        for x in range(0,w-15,16): tiles.setdefault(im.crop((x,y,x+16,y+16)).tobytes(),k)
for z in [M+'/v1710/jars/minecraft.jar',M+'/v125/jars/minecraft.jar',M+'/v1165/client.jar',M+'/v263/client.jar']+glob.glob(M+'/v1[56]*/**/*.jar',recursive=True):
    try: Z=zipfile.ZipFile(z)
    except Exception as e: continue
    for n in Z.namelist():
        if n.endswith('.png') and any(q in n for q in('block','item','terrain','entity/bed','painting','gui/')):
            try: addimg(os.path.basename(os.path.dirname(z)) + ':'+n,Image.open(io.BytesIO(Z.read(n))))
            except Exception: pass
print('tiles oficiales',len(tiles))
N=dict(pak(L+'/1.7.10/newfeatures.pak'))
for src,names in ((P,['assets/terrain.png','assets/blocks164.png','assets/gui/items.png']),(N,['assets/newfeatures.png','assets/newfeatures2.png','assets/newfeatures_items.png','assets/newfeatures_beds.png'])):
    for n in names:
        im=Image.open(io.BytesIO(src[n])).convert('RGBA'); t=ok=0; bad=[]
        for y in range(0,im.size[1]-15,16):
            for x in range(0,im.size[0]-15,16):
                b=im.crop((x,y,x+16,y+16)).tobytes()
                if not any(b[3::4]): continue
                t+=1
                if b in tiles: ok+=1
                else: bad.append((x//16,y//16))
        print(n,im.size,'celdas',t,'oficiales',ok,'otras',len(bad),bad[:14])

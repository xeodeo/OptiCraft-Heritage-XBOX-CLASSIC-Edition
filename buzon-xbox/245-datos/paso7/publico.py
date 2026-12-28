# publico.py origen.jar destino.jar: protected y de paquete -> public. Los nombres MCP reparten en paquetes lo que en el jar oficial iba junto.
import sys,zipfile,struct
def ab(f): return f if f&2 else (f&~4)|1
def clase(b):
    b=bytearray(b); u2=lambda i: struct.unpack_from('>H',b,i)[0]; u4=lambda i: struct.unpack_from('>I',b,i)[0]
    n=u2(8); i=10; k=1; utf={}
    while k<n:
        t=b[i]
        if t==1: l=u2(i+1); utf[k]=bytes(b[i+3:i+3+l]); i+=3+l
        elif t in(3,4,9,10,11,12,18): i+=5
        elif t in(5,6): i+=9; k+=1
        elif t in(7,8,16): i+=3
        elif t==15: i+=4
        else: raise Exception(t)
        k+=1
    struct.pack_into('>H',b,i,u2(i)|1); i+=6; i+=2+2*u2(i)
    for _ in 0,1:
        c=u2(i); i+=2
        for _ in range(c):
            struct.pack_into('>H',b,i,ab(u2(i))); a=u2(i+6); i+=8
            for _ in range(a): i+=6+u4(i+2)
    c=u2(i); i+=2
    for _ in range(c):
        if utf.get(u2(i))==b'InnerClasses':
            for j in range(u2(i+6)): p=i+8+8*j+6; struct.pack_into('>H',b,p,ab(u2(p)))
        i+=6+u4(i+2)
    return bytes(b)
z=zipfile.ZipFile(sys.argv[1]); o=zipfile.ZipFile(sys.argv[2],'w',zipfile.ZIP_DEFLATED)
for n in z.namelist(): d=z.read(n); o.writestr(n,clase(d) if n.endswith('.class') else d)
o.close()

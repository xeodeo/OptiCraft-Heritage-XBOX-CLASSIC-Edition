"""Otro jugador de protocolo 5, lo justo para cavar: Bot(nombre,puerto).cava(x,y,z) / suelta / cierra"""
import socket,struct,threading
def vi(n):
    o=b''
    while True:
        b=n&127; n>>=7; o+=bytes([b|(128 if n else 0)])
        if not n: return o
class Bot:
    def __init__(s,nombre,puerto):
        s.k=socket.create_connection(('127.0.0.1',puerto)); st=lambda t: vi(len(t))+t.encode()
        s.pk(0,vi(5)+st('127.0.0.1')+struct.pack('>H',puerto)+vi(2)); s.pk(0,st(nombre)); threading.Thread(target=s.lee,daemon=True).start()
    def pk(s,i,b): s.k.sendall(vi(len(vi(i)+b))+vi(i)+b)
    def lee(s):
        buf=b''
        try:
            while True:
                d=s.k.recv(65536)
                if not d: return
                buf+=d
                while True:
                    n=sh=i=0
                    while i<len(buf):
                        b=buf[i]; n|=(b&127)<<sh; sh+=7; i+=1
                        if not b&128: break
                    else: break
                    if len(buf)<i+n: break
                    p=buf[i:i+n]; buf=buf[i+n:]
                    if p[0]==0: s.pk(0,p[1:5])
        except OSError: pass
    def cava(s,x,y,z,e=0): s.pk(7,bytes([e])+struct.pack('>iBiB',x,y,z,2))
    def suelta(s,x,y,z): s.cava(x,y,z,1)
    def cierra(s): s.k.close()

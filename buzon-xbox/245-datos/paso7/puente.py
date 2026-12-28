"""Puente entre el cliente y el servidor 1.7.10 (cable 5, sin compresion): apunta con hora lo que manda el cliente y,
si se pide, retrasa los dos sentidos. uso: Puente(escucha, destino, fichero, retraso_ms)"""
import socket,struct,threading,time,queue
def vi(b,i):
    r=s=0
    while True:
        x=b[i]; i+=1; r|=(x&127)<<s; s+=7
        if x<128: return r,i
def st(b,i): n,i=vi(b,i); return b[i:i+n].decode('utf8','replace'),i+n
N={0:'keepalive',1:'chat',2:'usar_entidad',3:'quieto',4:'pos',5:'mirada',6:'pos_mirada',7:'cavar',8:'poner',9:'ranura',10:'brazo',11:'accion',12:'montura',13:'cierra',14:'click',15:'confirma',16:'creativo',17:'encantar',18:'cartel',19:'habilidades',20:'tab',21:'ajustes',22:'estado',23:'plugin'}
def lee(b):
    p,i=vi(b,0); u=lambda f: struct.unpack_from('>'+f,b,i); n=N.get(p,'%02x'%p)
    try:
        if p in(1,20): t=st(b,i)[0]
        elif p==2: t='id %d %s'%(u('ib')[0],('interactua','ataca')[u('ib')[1]])
        elif p==3: t='suelo=%d'%u('?')
        elif p==4: t='%.4f %.4f (%.4f) %.4f suelo=%d'%u('dddd?')
        elif p==5: t='%.2f %.2f suelo=%d'%u('ff?')
        elif p==6: t='%.4f %.4f (%.4f) %.4f %.2f %.2f suelo=%d'%u('ddddff?')
        elif p==7: t='estado %d en %d %d %d cara %d'%u('biBib')
        elif p==8: t='%d %d %d cara %d objeto %d'%u('iBibh')
        elif p==9: t=str(u('h')[0])
        elif p==11: t='accion %d dato %d'%u('ibi')[1:]
        elif p==12: t='lado %.2f frente %.2f salta %d agacha %d'%u('ff??')
        elif p in(13,22): t=str(u('b')[0])
        elif p==14: t='ventana %d hueco %d boton %d num %d modo %d'%u('bhbhb')
        elif p==21: s,i=st(b,i); t=s+' dist %d chat %d color %d dif %d capa %d'%struct.unpack_from('>bb?b?',b,i)
        elif p==23: s,i=st(b,i); l=struct.unpack_from('>h',b,i)[0]; t='%s %d bytes %s'%(s,l,b[i+2:i+2+(60 if s!='MC|BEdit' and s!='MC|BSign' else 7)])
        else: t=''
    except Exception as e: t='?? %s %s'%(e,b[:40].hex())
    return p,n,t
class Puente:
    def __init__(s,esc,dst,fich,ret=0):
        s.f=open(fich,'w',encoding='utf8'); s.ret=ret/1000; s.dst=dst; s.t0=time.time(); s.l=socket.socket(); s.l.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1); s.l.bind(('127.0.0.1',esc)); s.l.listen(4); s.k=threading.Lock(); threading.Thread(target=s.acepta,daemon=True).start()
    def nota(s,t):
        with s.k: s.f.write('%8.3f %s\n'%(time.time()-s.t0,t)); s.f.flush()
    def acepta(s):
        while True:
            try: c,_=s.l.accept()
            except OSError: return
            try: d=socket.create_connection(('127.0.0.1',s.dst))
            except OSError: c.close(); continue
            for a,b,up in((c,d,1),(d,c,0)): a.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1); threading.Thread(target=s.pasa,args=(a,b,up),daemon=True).start()
    def pasa(s,a,b,up):
        q=queue.Queue()
        def manda():
            while True:
                t,x=q.get()
                if t>time.time(): time.sleep(t-time.time())
                if x is None:
                    try: b.shutdown(socket.SHUT_WR)
                    except OSError: pass
                    return
                try: b.sendall(x)
                except OSError: return
        threading.Thread(target=manda,daemon=True).start(); buf=b''; fase=0
        while True:
            try: x=a.recv(65536)
            except OSError: x=b''
            if not x: s.nota(('C' if up else 'S')+' FIN'); q.put((time.time()+s.ret,None)); return
            q.put((time.time()+s.ret,x)); buf+=x; i=0
            while True:
                try: n,j=vi(buf,i)
                except IndexError: break
                if len(buf)<j+n: break
                p=buf[j:j+n]; i=j+n
                if up:
                    if fase<2: s.nota('C entrada %s'%p[:40].hex()); fase+=1
                    else: s.nota('C %s %s'%lee(p)[1:])
                else:
                    k=vi(p,0)[0]
                    if fase>0 and k in(0x25,0x2f,0x37,0x3a,0x08,0x0e,0x13): s.nota('S %02x %d bytes %s'%(k,n,p[1:25].hex() if k in(0x2f,0x25) else ''))
                    elif fase==0: fase=1; s.nota('S login %s'%p[:1].hex())
            buf=buf[i:]

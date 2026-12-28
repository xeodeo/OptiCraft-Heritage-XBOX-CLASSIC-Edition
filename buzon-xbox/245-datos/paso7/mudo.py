"""mudo.py escucha destino: servidor que no contesta al estado ni al ping antiguo, pero deja entrar. Para la deteccion fallida."""
import socket,sys,threading
def pasa(a,b):
    try:
        while True:
            d=a.recv(65536)
            if not d: break
            b.sendall(d)
    except OSError: pass
    for s in (a,b):
        try: s.shutdown(2)
        except OSError: pass
def uno(c):
    c.settimeout(20)
    try: d=c.recv(65536)
    except OSError: c.close(); return
    # saludo: longitud, 0, protocolo, texto, puerto, estado (1 = consulta, 2 = entrar). FE = ping antiguo
    if not d or d[0]==0xFE: print('ping antiguo, callado',flush=True); c.close(); return
    n=d[0]
    if d[n]!=2: print('estado con protocolo',d[2:4].hex(),'callado',flush=True); c.close(); return
    print('ENTRAR con protocolo',d[2],flush=True); c.settimeout(None)
    s=socket.create_connection(('127.0.0.1',int(sys.argv[2]))); s.sendall(d); threading.Thread(target=pasa,args=(c,s),daemon=True).start(); pasa(s,c)
if __name__=='__main__':
    l=socket.socket(); l.bind(('127.0.0.1',int(sys.argv[1]))); l.listen(8)
    while True: threading.Thread(target=uno,args=(l.accept()[0],),daemon=True).start()

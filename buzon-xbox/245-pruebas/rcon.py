import socket,struct,sys,time
def rcon(cmds,port=25611,pw='opticraft',pause=0.05):
    s=socket.create_connection(('127.0.0.1',port),10); s.settimeout(10)
    def tx(i,t,b): d=struct.pack('<ii',i,t)+b.encode()+b'\0\0'; s.sendall(struct.pack('<i',len(d))+d)
    def rx():
        h=b''
        while len(h)<4: h+=s.recv(4-len(h))
        n=struct.unpack('<i',h)[0]; d=b''
        while len(d)<n: d+=s.recv(n-len(d))
        return d[8:-2].decode('utf8','replace')
    tx(1,3,pw); rx(); out=[]
    for c in cmds:
        tx(2,2,c); out.append(rx()); time.sleep(pause)
    s.close(); return out
if __name__=='__main__':
    for c,r in zip(sys.argv[2:],rcon(sys.argv[2:],int(sys.argv[1]))): print('>',c,'\n ',r)

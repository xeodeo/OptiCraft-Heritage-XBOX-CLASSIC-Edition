"""deteccion.py exe...: arranca cada servidor de prueba y pregunta con cada p_poll. No usa xemu."""
import sys,os,subprocess,time
exes=sys.argv[1:]; H=os.path.dirname(os.path.abspath(__file__)); src=open(H+r'\prueba_net.py',encoding='utf-8').read().split('def una(v):')[0]
ROOT=os.path.abspath(os.path.join(H,'..','..')); sys.argv=['x','x']; __file__=H+r'\prueba_net.py'; exec(src)
env=dict(os.environ,PATH=r'C:\msys64\mingw64\bin;'+os.environ['PATH'])
def pregunta(port):
    for e in exes: print('   ',os.path.basename(os.path.dirname(e)),subprocess.run([e,str(port)],capture_output=True,text=True,env=env,timeout=90).stdout.strip(),flush=True)
for v in V:
    d,jar,java,port,proto,_=V[v]; log=ROOT+r'\buzon-xbox\245-pruebas\det-%s.log'%v; f=open(log,'wb'); s=subprocess.Popen([java,'-Xmx1G','-jar',jar,'nogui'],cwd=d,stdin=subprocess.PIPE,stdout=f,stderr=subprocess.STDOUT)
    try:
        t=time.time()
        while 'For help, type' not in open(log,errors='replace').read():
            if time.time()-t>150 or s.poll() is not None: print(v,'NO ARRANCA'); break
            time.sleep(1)
        print(v,'protocolo',proto); pregunta(port)
        if v=='1.7.10':
            m=subprocess.Popen([sys.executable,H+r'\paso7\mudo.py','25646',str(port)]); time.sleep(1); print('mudo'); pregunta(25646); m.kill()
    finally:
        try: s.stdin.write(b'stop\n'); s.stdin.flush(); s.wait(40)
        except Exception: s.kill()
        f.close()
print('FIN-DET',flush=True)

# 28-12: leaving the game from the menu (network section freed). Three ISOs of the same build.
import subprocess, sys, time, os, re, shutil
B=r"C:\Users\xeodeo\Desktop\Minecraft en xboox clasico"; SP=B+r"\buzon-xbox\scripts-claude\compilar"
I=B+r"\wt-1710\bin\xbox-autotest\iso"; D=B+r"\buzon-xbox\261-salir"; os.makedirs(D,exist_ok=True)
X=sys.argv[1]; cfg=SP+r"\xemu-salir.toml"
open(cfg,"w",encoding="utf-8").write(open(r"C:\RetroXeo\emulators\xemu\xemu.toml",encoding="utf-8").read().replace("mem_limit = '128'","mem_limit = '64'"))
ac=I+r"\autoconnect.txt"; g=B+r"\wt-1710\build\autoconnect.txt.guardado"
if os.path.exists(ac): shutil.move(ac,g)
try:
    for name,ex,cyc in (("arreglo","160 1",None),("mundo","160 1","1 15")):
        open(I+r"\autoexit.txt","w").write(ex)
        c=I+r"\autocycle.txt"
        if os.path.exists(c): os.remove(c)
        if cyc: open(c,"w").write(cyc)
        iso=D+rf"\{name}.iso"
        if os.path.exists(iso): os.remove(iso)
        subprocess.run([X,"-c",I,iso],stdout=subprocess.DEVNULL,check=True)
        out=D+rf"\{name}.txt"
        if os.path.exists(out): os.remove(out)
        l=subprocess.Popen([sys.executable,"-u",SP+r"\escuchar235.py","9998",out])
        x=subprocess.Popen([r"C:\RetroXeo\emulators\xemu\xemu.exe","-config_path",cfg,"-dvd_path",iso])
        t=time.time(); s=""; fin=None
        try:
            while time.time()-t<170 and x.poll() is None:
                time.sleep(1)
                try: s=open(out,encoding="utf-8",errors="replace").read()
                except OSError: continue
                if fin is None and ("unhandled exception" in s or s.count(" BUILD ")>1): fin=time.time()
                if fin is None and "Stopping!" in s and os.path.getmtime(out)<time.time()-15: fin=time.time()
                if fin and time.time()-fin>4: break
        finally:
            if x.poll() is None: x.kill()
            time.sleep(1); l.kill()
        print("##",name,f"{time.time()-t:.0f}s crash={'unhandled exception' in s} arranques={s.count(' BUILD ')}",flush=True)
        for m in re.findall(r".*(?:autoexit|autocycle quit|Stopping!|for exit|section loaded|unhandled).*",s): print("  ",m[:140],flush=True)
        os.remove(iso)
finally:
    for f in ("autoexit.txt","autocycle.txt"):
        if os.path.exists(I+"\\"+f): os.remove(I+"\\"+f)
    if os.path.exists(g): shutil.move(g,ac)

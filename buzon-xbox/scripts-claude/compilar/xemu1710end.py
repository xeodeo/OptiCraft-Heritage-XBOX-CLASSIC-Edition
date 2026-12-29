# End/sunset check of wt-1710 (28-12): own xemu with 64 MB, log on 9998, one capture per "endfix step".
import subprocess, sys, time, re, os
B = r"C:\Users\xeodeo\Desktop\Minecraft en xboox clasico"
SP = B + r"\buzon-xbox\scripts-claude\compilar"
D = B + r"\buzon-xbox\260-capturas"; os.makedirs(D, exist_ok=True)
out = D + r"\log.txt"; cfg = SP + r"\xemu-end.toml"
t = open(r"C:\RetroXeo\emulators\xemu\xemu.toml", encoding="utf-8").read().replace("mem_limit = '128'", "mem_limit = '64'")
open(cfg, "w", encoding="utf-8").write(t)
if os.path.exists(out): os.remove(out)
lis = subprocess.Popen([sys.executable, "-u", SP + r"\escuchar235.py", "9998", out])
xe = subprocess.Popen([r"C:\RetroXeo\emulators\xemu\xemu.exe", "-config_path", cfg, "-dvd_path", B + r"\wt-1710\bin\xbox-autotest\OptiCraft.iso"])
seen, end = 0, time.time() + int(sys.argv[1])
try:
    while time.time() < end and xe.poll() is None:
        time.sleep(0.3)
        try: s = open(out, encoding="utf-8", errors="replace").read()
        except OSError: continue
        ev = re.findall(r"endfix step=(\d+) shaders=(\d) old=(\d) far=(\d+) end=(\d)", s)
        for e in ev[seen:]:
            print(time.strftime("%H:%M:%S"), e, flush=True)
            time.sleep(4)
            if int(e[0]) < 9:
                subprocess.run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", SP + r"\captura-pid.ps1", "-Out", D + f"\\paso{e[0]}-sh{e[1]}-old{e[2]}.png", "-XemuPid", str(xe.pid)])
        seen = len(ev)
        if ev and int(ev[-1][0]) >= 13: break
finally:
    if xe.poll() is None: xe.kill()
    time.sleep(1); lis.kill()

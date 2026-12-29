# render-oldgen (buzon 259): boots the wt-1710-portal autotest ISO (64 MB copy of the config), logs UDP 9998
# to <out>, captures only its own window at the "cap-*" phases and closes only the processes it started.
import subprocess, sys, time, re, os
out, secs = sys.argv[1], int(sys.argv[2])
B = r"C:\Users\xeodeo\Desktop\Minecraft en xboox clasico"
SP = B + r"\buzon-xbox\scripts-claude\compilar"
cfg = SP + r"\xemu-portal.toml"
t = open(r"C:\RetroXeo\emulators\xemu\xemu.toml", encoding="utf-8").read().replace("mem_limit = '128'", "mem_limit = '64'")
open(cfg, "w", encoding="utf-8").write(t)
if os.path.exists(out): os.remove(out)
lis = subprocess.Popen([sys.executable, "-u", SP + r"\escuchar235.py", "9998", out])
xe = subprocess.Popen([r"C:\RetroXeo\emulators\xemu\xemu.exe", "-config_path", cfg, "-dvd_path", B + r"\wt-1710-portal\bin\xbox-autotest\OptiCraft.iso"])
print("xemu", xe.pid, "listener", lis.pid, flush=True)
seen, end, cap = 0, time.time() + secs, os.path.splitext(out)[0]
try:
    while time.time() < end and xe.poll() is None:
        time.sleep(0.5)
        try: s = open(out, encoding="utf-8").read()
        except OSError: continue
        ev = re.findall(r"begin (\S+) w\d mode", s)
        for name in ev[seen:]:
            print(time.strftime("%H:%M:%S"), name, flush=True)
            if name in ("nether-h", "over-h", "nether-disk"):
                time.sleep(4)
                subprocess.run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", SP + r"\captura-pid.ps1", "-Out", f"{cap}-{name}.png", "-XemuPid", str(xe.pid)])
        seen = len(ev)
        if "done" in ev: break
finally:
    if xe.poll() is None: xe.kill()
    time.sleep(1); lis.kill()

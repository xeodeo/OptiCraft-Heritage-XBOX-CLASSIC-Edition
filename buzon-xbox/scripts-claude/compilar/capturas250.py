# mem-1710 (buzon 250): follows a netlog file while xemu runs and, for every
# "[autochest] SNAP <name>" line, captures the xemu window to <dir>/<name>.png.
#   python capturas250.py <netlog> <dir> <seconds>
import os, re, subprocess, sys, time
log, out, secs = sys.argv[1], sys.argv[2], float(sys.argv[3])
os.makedirs(out, exist_ok=True)
cap = r"C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xbox-spike\captura.ps1"
end = time.time() + secs
pos = 0
while time.time() < end:
    try:
        with open(log, 'rb') as f:
            f.seek(pos)
            data = f.read()
            pos += len(data)
    except OSError:
        data = b''
    for m in re.finditer(rb'\[autochest\] SNAP (\S+)', data):
        name = m.group(1).decode()
        time.sleep(1.0)
        subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', cap,
                        '-Out', os.path.join(out, name + '.png')], capture_output=True)
        print('captured', name, flush=True)
    time.sleep(0.5)

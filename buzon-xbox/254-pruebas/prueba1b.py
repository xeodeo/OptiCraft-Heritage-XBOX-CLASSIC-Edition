"""Buzon 254, step 1b: boots the autotest build of wt-1710-sinarte with a given assets.pak and
photographs each screen of XboxAutotest254.cpp. Run under BUILD.lock (turno.sh).
usage: python -I prueba1b.py <name> <assets.pak> <newfeatures.pak> <scratch dir> [seconds]
Uses a copy of the xemu disk, so the worlds and options of the user stay untouched, and closes
only the xemu and the listener it opens."""
import os, re, shutil, subprocess, sys, time
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
SP = ROOT + r'\buzon-xbox\scripts-claude\compilar'
XISO = ROOT + r'\xbox-tools\artifacts\extract-xiso.exe'
XEMU = r'C:\RetroXeo\emulators\xemu'
TREE = ROOT + r'\wt-1710-sinarte'
name, pak, newf, tmp = sys.argv[1:5]
limit = int(sys.argv[5]) if len(sys.argv) > 5 else 600
out = os.path.dirname(os.path.abspath(__file__)) + '\\' + name
shutil.rmtree(out, ignore_errors=True); os.makedirs(out)
stage, iso, hdd = (os.path.join(tmp, name + s) for s in ('-iso', '.iso', '-hdd.qcow2'))
shutil.rmtree(stage, ignore_errors=True); os.makedirs(stage)
# Only what a clean install has: XBE, the two paks and the protocol tables.
shutil.copy(TREE + r'\bin\xbox-autotest\iso\default.xbe', stage)
shutil.copy(pak, stage + r'\assets.pak'); shutil.copy(newf, stage + r'\newfeatures.pak')
shutil.copytree(TREE + r'\resources\proto', stage + r'\data\resources\proto')
open(stage + r'\menu254.txt', 'w').write('1\n')
if os.path.exists(iso): os.remove(iso)
subprocess.run([XISO, '-c', stage, iso], stdout=subprocess.DEVNULL, check=True)
shutil.copy(r'C:\RetroXeo\saves\xbox\xbox_hdd.qcow2', hdd)
cfg = os.path.join(tmp, name + '.toml')
t = open(XEMU + r'\xemu.toml', encoding='utf-8').read()
t = re.sub(r"mem_limit = '\d+'", "mem_limit = '64'", t)
t = re.sub(r"hdd_path = .*", lambda m: "hdd_path = '%s'" % hdd, t)
open(cfg, 'w', encoding='utf-8').write(t)
log = out + r'\log.txt'; open(log, 'w').close()
listener = subprocess.Popen([sys.executable, '-u', SP + r'\escuchar235.py', '9998', log])
xemu = subprocess.Popen([XEMU + r'\xemu.exe', '-config_path', cfg, '-dvd_path', iso])
pos = 0; start = time.time(); shots = 0; ended = False
try:
    while time.time() - start < limit and xemu.poll() is None and not ended:
        time.sleep(.3)
        with open(log, 'rb') as f:
            f.seek(pos); data = f.read()
        cut = data.rfind(b'\n') + 1; pos += cut
        for m in re.finditer(rb'\[menu254\] (SNAP|begin) (\S+)', data[:cut]):
            step = m.group(2).decode()
            if m.group(1) == b'SNAP':
                subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', SP + r'\cap208.ps1',
                                '-Out', '%s\\%02d-%s.png' % (out, shots, step), '-XPid', str(xemu.pid)],
                               stdout=subprocess.DEVNULL)
                shots += 1
            ended |= step == 'end'
    print(name, 'finished' if ended else 'NOT finished', 'shots', shots, 'in %d s' % (time.time() - start))
finally:
    for p in (xemu, listener): p.kill(); p.wait()
    time.sleep(1); os.remove(hdd); os.remove(iso); shutil.rmtree(stage, ignore_errors=True)

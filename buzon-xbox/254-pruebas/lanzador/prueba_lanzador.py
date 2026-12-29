"""Buzon 254: tests the launcher (XBOX_LAUNCHER_TEST build of wt-wifi) in xemu against a local release.
Run under BUILD.lock (turno.sh). usage: python -I prueba_lanzador.py <scenario> <scratch dir> [seconds]
Uses a copy of the xemu disk and closes only the xemu it opens."""
import hashlib, os, random, re, shutil, socket, subprocess, sys, threading, time
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
XISO = ROOT + r'\xbox-tools\artifacts\extract-xiso.exe'; XEMU = r'C:\RetroXeo\emulators\xemu'
TREE = ROOT + r'\wt-wifi'; ART = r'C:\Users\xeodeo\Desktop\release nueva\OptiCraft\data'
TEST_XBE = open(TREE + r'\bin\xbox-launcher-test\iso\default.xbe', 'rb').read()
MB = 1 << 20
name, tmp = sys.argv[1:3]; limit = int(sys.argv[3]) if len(sys.argv) > 3 else 900
out = os.path.join(HERE, name); shutil.rmtree(out, ignore_errors=True); os.makedirs(out)
log = open(out + r'\log.txt', 'w', encoding='utf-8'); t0 = time.time(); lk = threading.Lock()
def say(s):
    with lk: log.write('%7.1f %s\n' % (time.time() - t0, s)); log.flush()

# --- release ---
def blob(tag, size): return random.Random(tag).randbytes(size)
files, assets, modes, tokens = {}, {}, {}, {}   # path -> bytes; asset -> bytes; asset -> faults
def put(path, data): files[path] = data
def publish(build):
    rows = ['# build ' + build]
    for p, d in files.items():
        h = hashlib.sha256(d).hexdigest(); a = p.replace('/', '__').replace(' ', '_') + '.' + h[:8]; assets[a] = d
        rows.append('%s %d %s %s' % (p.replace(' ', '%20'), len(d), h, a))
    assets['manifest.txt'] = ('\n'.join(rows) + '\n').encode()
def fault(path, **kw):
    a = path.replace('/', '__') + '.' + hashlib.sha256(files[path]).hexdigest()[:8]; modes[a] = kw
def version(v, pak):
    for x in ('OptiCraft', 'OptiCraft_720p', 'OptiCraft_exp', 'OptiCraft_exp_720p'): put(f'{v}/{x}.xbe', blob(v + x, 100000))
    put(v + '/assets.pak', blob(v + 'pak', pak)); put(v + '/version.txt', b'Minecraft %s (relleno).' % v.encode())
    put(v + '/texturepacks/Legacy Console.pak', blob(v + 'lc', 70000)); put(v + '/data/resources/proto/a.ocproto', blob(v + 'a', 9000))

GITHUB = ('https://github.com/xeodeo/OptiCraft-Heritage-XBOX-CLASSIC-Edition/releases/download/xbox-v1.3/'
          'OptiCraft-Xbox-v1.3-texturepacks.zip', 7032039, '57a38da687d17847fad1857deebd0a2d943888909653cec29f2b4087a2d3487f')

def serve(c):
    try:
        req = b''
        while b'\r\n\r\n' not in req:
            d = c.recv(4096)
            if not d: return
            req += d
        head = req.decode('latin-1'); path = head.split(' ')[1]; m = re.search(r'Range: bytes=(\d+)-', head)
        start = int(m.group(1)) if m else 0
        def reply(st, extra='', body=b''): c.sendall(('HTTP/1.1 %s\r\n%sContent-Length: %d\r\n\r\n' % (st, extra, len(body))).encode() + body)
        if path.startswith('/r/'):          # the release URL: GitHub answers with a signed link
            a = path[3:]
            if a == 'github': say('SRV redirect to GitHub range=%s' % start); return reply('302 Found', 'Location: %s\r\n' % GITHUB[0])
            if a not in assets: say('SRV 404 ' + a); return reply('404 Not Found')
            tk = '%08x' % random.getrandbits(32); tokens[tk] = a
            return reply('302 Found', 'Location: http://10.0.2.2:8256/cdn/%s/%s\r\n' % (tk, 'x' * 700))
        a = tokens.pop(path.split('/')[2], None); f = modes.get(a, {}); data = assets.get(a, b'')
        if a is None: return reply('403 Forbidden')
        if f.get('expired', 0) > 0: f['expired'] -= 1; say('SRV %s 403 expired' % a); return reply('403 Forbidden')
        if f.get('busy', 0) > 0: f['busy'] -= 1; say('SRV %s 503' % a); return reply('503 Busy')
        if start and f.get('norange'): start = -1
        if start >= len(data) and start: say('SRV %s 416' % a); return reply('416 Range Not Satisfiable')
        body = bytearray(data[max(start, 0):])
        if f.get('corrupt', 0) > 0: f['corrupt'] -= 1; body[len(body) // 2] ^= 1
        st = '206 Partial Content\r\nContent-Range: bytes %d-%d/%d' % (start, len(data) - 1, len(data)) if start > 0 else '200 OK'
        n = len(body); end = 'full'
        if f.get('cut', 0) > 0: f['cut'] -= 1; n = min(n, f['at']); end = 'cut'
        if f.get('stall', 0) > 0: f['stall'] -= 1; n = min(n, f['at']); end = 'stall'
        say('SRV %s from=%d send=%d %s' % (a, start, n, end)); begin = time.time()
        c.sendall(('HTTP/1.1 %s\r\nContent-Length: %d\r\n\r\n' % (st, len(body))).encode()); c.sendall(body[:n])
        if end == 'stall': time.sleep(25)
        say('SRV %s sent %d in %.1f s' % (a, n, time.time() - begin))
    except OSError as e: say('SRV closed by the console (%s)' % type(e).__name__)
    finally: c.close()
def server():
    s = socket.socket(); s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1); s.bind(('127.0.0.1', 8256)); s.listen(16)
    while True: threading.Thread(target=serve, args=(s.accept()[0],), daemon=True).start()

# --- scenarios: script for the console, and what each mark changes here ---
def r1(): version('1.7.10', 6 * MB); put('default.xbe', TEST_XBE); publish('uno')
def r2(): version('1.8.9', 5 * MB); publish('dos')
def r3(): put('1.7.10/assets.pak', blob('nuevo3', 3 * MB)); publish('tres'); fault('1.7.10/assets.pak', corrupt=2)
def r4(): put('1.7.10/assets.pak', blob('nuevo4', 6 * MB)); publish('cuatro')
def r5(): put('1.7.10/assets.pak', blob('nuevo5', 3 * MB)); publish('cinco'); fault('1.7.10/assets.pak', cut=2, at=1 * MB, norange=1, expired=1, busy=1)
def r6(): put('1.7.10/assets.pak', blob('nuevo6', 2 * MB)); put('1.7.10/version.txt', b'Seis.'); publish('seis')
def r7(): put('default.xbe', TEST_XBE + bytes(4096)); put('1.7.10/assets.pak', blob('nuevo7', 2 * MB)); publish('siete')
def cut1(): fault('1.7.10/assets.pak', cut=2, at=2 * MB)
def gh():
    assets['manifest.txt'] += b'9.9.9/packs.zip %d %s github\n' % (GITHUB[1], GITHUB[2].encode())
def big(): version('1.7.10', int(os.environ.get('GRANDE', '80')) * MB); publish('grande')
S = {
 'todo': (r1, '''check
mark foto-vacia
pick 1.7.10
mark cut1
press Y
bytes 1
mark foto-bajando
end
mark foto-hecho
press B
ls
mark r2
reboot
check
mark foto-version-nueva
pick 1.8.9
sleep 500
mark foto-189
press Y
bytes 2
press B
end
mark foto-parado
press B
ls
reboot
check
pick 1.8.9
press Y
bytes 3
mark kill
sleep 6000
check
pick 1.8.9
press Y
end
press B
ls
mark r3
reboot
check
pick 1.7.10
press Y
end
mark foto-danado
press B
ls
press Y
end
press B
ls
mark r4
reboot
check
pick 1.7.10
fill 10
press Y
end
mark foto-sin-espacio
press B
fill 20
press Y
bytes 2
fill 1
end
mark foto-disco-lleno
press B
fill -1
ls
press Y
end
press B
mark r5
reboot
check
pick 1.7.10
press Y
end
press B
press Y
end
mark foto-al-dia
press B
mark r6
reboot
check
pick 1.7.10
swapcut 2
press Y
end
check
ls
pick 1.7.10
press Y
end
press B
ls
mark gh
reboot
check
pick 9.9.9
press Y
end
press B
ls
mark fin'''),
 'disco': (r1, '''check
hd
check
mark foto-hd-vacio
pick 1.7.10
press Y
end
press B
ls
mark r7
reboot
check
pick 1.7.10
sleep 500
mark foto-hd-nuevo
press Y
end
mark foto-hd-hecho
press B
ls
reboot
check
pick 1.7.10
press Y
end
press B
mark fin'''),
 'velocidad': (r1, '''check
pick 1.7.10
press Y
end
mark fin'''),
 'cluster': (r1, '''check
fill 5
pick 1.7.10
press Y
end
press B
cluster 65536
press Y
end
press B
cluster 0
fill -1
hd
check
pick 1.7.10
press Y
end
mark fin'''),
 'grande': (big, '''check
pick 1.7.10
press Y
bytes 40
mark foto-grande
end
press B
ls
mark fin'''),
}
# The public build has no script: it only has to start, read the list and show it.
if name == 'publico': TEST_XBE = open(TREE + r'\bin\xbox-launcher\iso\default.xbe', 'rb').read(); S[name] = (r1, '')
first, script = S[name]; first()
stage, iso, hdd, cfg = (os.path.join(tmp, name + s) for s in ('-iso', '.iso', '-hdd.qcow2', '.toml'))
shutil.rmtree(stage, ignore_errors=True); os.makedirs(stage)
open(stage + r'\default.xbe', 'wb').write(TEST_XBE); shutil.copytree(ART, stage + r'\data')
open(stage + r'\prueba.txt', 'w', newline='\n').write(script + '\n')
open(stage + r'\wifi-base.txt', 'w').write('http://10.0.2.2:8256/r/'); open(stage + r'\wifi-limpiar.txt', 'w').write('1')
if os.path.exists(iso): os.remove(iso)
subprocess.run([XISO, '-c', stage, iso], stdout=subprocess.DEVNULL, check=True)
shutil.copy(r'C:\RetroXeo\saves\xbox\xbox_hdd.qcow2', hdd)
t = open(XEMU + r'\xemu.toml', encoding='utf-8').read()
t = re.sub(r"mem_limit = '\d+'", "mem_limit = '64'", t); t = re.sub(r"hdd_path = .*", lambda m: "hdd_path = '%s'" % hdd, t)
open(cfg, 'w', encoding='utf-8').write(t)
def boot(): return subprocess.Popen([XEMU + r'\xemu.exe', '-config_path', cfg, '-dvd_path', iso])
threading.Thread(target=server, daemon=True).start()
u = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); u.bind(('0.0.0.0', 9998)); u.settimeout(1)
xemu = boot(); shots = 0; end = False; last = time.time()
def restart():
    global xemu
    say('PC: power cut'); xemu.kill(); xemu.wait(); time.sleep(1); xemu = boot()
try:
    while time.time() - t0 < limit and not end:
        try: line = u.recvfrom(4096)[0].decode('latin-1').strip(); last = time.time()
        except socket.timeout:
            if name == 'publico':
                if time.time() - t0 > 40:
                    subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', ROOT + r'\buzon-xbox\scripts-claude\compilar\cap208.ps1',
                                    '-Out', out + r'\publico.png', '-XPid', str(xemu.pid)], stdout=subprocess.DEVNULL); end = True
                continue
            # swapcut resets to the dashboard: nothing talks until the power button is used
            if time.time() - last > 25: restart(); last = time.time()
            continue
        say(line); m = re.match(r'MARK (\S+)', line)
        if not m: continue
        k = m.group(1)
        if k == 'fin': end = True
        elif k == 'kill': time.sleep(1.6); restart()
        elif k.startswith('foto-'):
            subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', ROOT + r'\buzon-xbox\scripts-claude\compilar\cap208.ps1',
                            '-Out', '%s\\%02d-%s.png' % (out, shots, k[5:]), '-XPid', str(xemu.pid)], stdout=subprocess.DEVNULL); shots += 1
        else: globals()[k]()
    if name == 'cluster':
        for c in (16384, 65536): print('expected cluster=%d need=%d KB' % (c, 8192 + sum((len(d) + c - 1) // c * c for d in files.values()) // 1024))
    print(name, 'finished' if end else 'NOT finished', 'in %d s' % (time.time() - t0))
finally:
    xemu.kill(); xemu.wait(); time.sleep(1)
    for f in (hdd, iso, cfg): os.remove(f)
    shutil.rmtree(stage, ignore_errors=True)

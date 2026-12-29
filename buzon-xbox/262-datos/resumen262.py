# Per phase summary of an XboxAutotest262 log (buzon 262): python resumen262.py r3.txt
import re, sys
ph, order = {}, []
cur = None
for l in open(sys.argv[1], encoding="utf-8", errors="replace"):
    m = re.search(r"\[t262\] begin (\S+)", l)
    if m: cur = m[1]; order.append(cur); ph[cur] = dict(fps=[], free=[], lists=[], never=[], view=[], slow=[], spike=0, q=[], b=0, bms=[], req=0, map=[], op=[]); 
    m2 = re.search(r"free=(\d+)KB", l)
    if cur is None: continue
    p = ph[cur]
    if m2 and "mesh trim" not in l: p["free"].append(int(m2[1]))
    m = re.search(r"xbox.perf\] fps=([\d.]+).*opaque=([\d.]+)", l)
    if m: p["fps"].append(float(m[1])); p["op"].append(float(m[2]))
    m = re.search(r"\] lists=(\d+) \((\d+)KB", l)
    if m: p["lists"].append(int(m[2]))
    m = re.search(r"neverBuilt=(\d+) \(in view (\d+)", l)
    if m: p["never"].append(int(m[1])); p["view"].append(int(m[2]))
    m = re.search(r"slow chunk\w+ ([\d.]+)ms.*map=(\d+).*freeKB=(\d+)", l)
    if m: p["slow"].append(float(m[1])); p["map"].append(int(m[2])); p["free"].append(int(m[3]))
    if "xbox.spike" in l: p["spike"] += 1
    m = re.search(r"builds=(\d+) avg=([\d.]+)ms \(reading ([\d.]+)ms\) max=([\d.]+)ms quads=(\d+) requests=(\d+)", l)
    if m and int(m[1]):
        n = int(m[1]); p["b"] += n; p["q"].append((n, int(m[5]))); p["bms"].append((n, float(m[2]), float(m[3]), float(m[4]))); p["req"] += int(m[6])
av = lambda v: sum(v) / len(v) if v else 0
for k in order:
    p = ph[k]
    s = f"{k:22} fps {av(p['fps']):5.0f} (min {min(p['fps'] or [0]):4.0f}) opaque {av(p['op']):4.1f} free min {min(p['free'] or [0]):5} end {p['free'][-1] if p['free'] else 0:5} mesh {p['lists'][-1] if p['lists'] else 0:5}KB never {p['never'][-1] if p['never'] else 0:4} view avg {av(p['view']):4.0f} | slow chunk {len(p['slow'])} sum {sum(p['slow']):.0f}ms map {max(p['map'] or [0])} spikes {p['spike']}"
    if p["b"]:
        n = p["b"]
        s += f" | far builds {n} quads {sum(a*b for a,b in p['q'])/n:.0f} mesh {sum(a*b for a,b,_,_ in p['bms'])/n:.1f}ms read {sum(a*c for a,_,c,_ in p['bms'])/n:.1f}ms max {max(d for *_,d in p['bms'])} req {p['req']}"
    print(s)

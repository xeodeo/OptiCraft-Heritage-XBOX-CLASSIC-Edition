"""Buzon 234: summary of bench234.py logs (one line per run and phase).

  python -I bench234_resumen.py netlog-234-*.txt
"""
import re
import statistics
import sys

PERF = re.compile(r"\[xbox\.perf\] fps=([\d.]+) frame=([\d.]+)ms present=([\d.]+)ms .*opaque=([\d.]+) ent=([\d.]+)")
LOOP = re.compile(r"\[xbox\.perf\] loop per frame: ticks=([\d.]+)ms .* render=([\d.]+)ms")
FREE = re.compile(r"freeKB=(-?\d+)")
DEV = re.compile(r"push buffer (\d+)KB kickoff (\d+)KB .* device took (-?\d+)KB")


def summarize(path):
    phase = None
    skip = 0
    data = {}
    device = None
    free = {}
    sound = []
    for line in open(path, encoding="utf-8", errors="replace"):
        m = DEV.search(line)
        if m:
            device = m.groups()
        if "[bench] phase=" in line:
            phase = line.split("phase=")[1].split()[0]
            skip = 2   # the first reports still include the phase change
            data.setdefault(phase, {"fps": [], "frame": [], "present": [], "ent": [], "render": [], "ticks": []})
        if "[bench] done" in line:
            phase = None
        if "[sound] bench" in line:
            sound.append(line.split("[sound] ", 1)[1].strip())
        if phase is None:
            continue
        if "[xbox.fpu]" in line or "[bench]" in line:
            m = FREE.search(line)
            if m:
                free.setdefault(phase, []).append(int(m.group(1)))
        m = PERF.search(line)
        if m:
            if skip > 0:
                skip -= 1
                continue
            d = data[phase]
            d["fps"].append(float(m.group(1)))
            d["frame"].append(float(m.group(2)))
            d["present"].append(float(m.group(3)))
            d["ent"].append(float(m.group(5)))
            continue
        m = LOOP.search(line)
        if m and skip == 0:
            data[phase]["ticks"].append(float(m.group(1)))
            data[phase]["render"].append(float(m.group(2)))
    print(f"== {path}  push/kickoff/device KB = {device}")
    for ph, d in data.items():
        if not d["fps"]:
            continue
        mean = lambda k: statistics.mean(d[k]) if d[k] else float("nan")
        worst = max(d["frame"]) if d["frame"] else float("nan")
        fr = free.get(ph, [])
        print(f"  {ph:6s} n={len(d['fps']):2d} fps={mean('fps'):5.1f} frame={mean('frame'):5.1f}ms (peor {worst:5.1f})"
              f" render={mean('render'):5.1f}ms present={mean('present'):4.1f} ent={mean('ent'):4.1f}"
              f" ticks={mean('ticks'):4.1f} freeKB min={min(fr) if fr else '-'}")
    for s in sound:
        print("  ", s)


for p in sys.argv[1:]:
    summarize(p)

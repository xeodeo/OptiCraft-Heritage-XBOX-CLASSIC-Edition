# buzon 263: far terrain steps and the control loop of a t263 log: python pasos263.py log...
import re, sys
for f in sys.argv[1:]:
    b = 0; t = [0, 0, 0]; mx = []; o4 = 0; o25 = 0; n = c4 = 0; cm = 0; frames = 0
    for l in open(f, encoding="utf-8", errors="replace"):
        m = re.search(r"builds=(\d+) read=([\d.]+) mesh=([\d.]+) upload=([\d.]+) ms each, longest step ([\d.]+) ([\d.]+) ([\d.]+), over 4 ms (\d+) (\d+) (\d+), over 25 ms (\d+) (\d+) (\d+)", l)
        if m and int(m[1]):
            k = int(m[1]); b += k
            for i in range(3): t[i] += k * float(m[2 + i])
            mx.append(max(float(m[5]), float(m[6]), float(m[7]))); o4 += sum(int(m[i]) for i in (8, 9, 10)); o25 += sum(int(m[i]) for i in (11, 12, 13))
        m = re.search(r"control n=(\d+) avg=[\d.]+ms max=([\d.]+)ms over4=(\d+)", l)
        if m: n += int(m[1]); c4 += int(m[3]); cm = max(cm, float(m[2]))
    mx.sort()
    print(f, "columns", b, "ms per column read %.2f mesh %.2f upload %.2f" % tuple(x / max(b, 1) for x in t), "| steps over 4 ms", o4, "over 25", o25, "| longest per 5 s: median", mx[len(mx) // 2] if mx else 0, "| control loop 0.12 ms: frames", n, "over 4 ms", c4, "(%.1f%%)" % (100 * c4 / max(n, 1)), "max", cm)

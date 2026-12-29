# buzon 263: compares the chunk hashes of two t263 seed runs: python semillas263.py a.txt b.txt
import re, sys
def load(f):
    raw, deco, order = {}, {}, []
    for l in open(f, encoding="utf-8", errors="replace"):
        m = re.search(r"\[t263h\] raw (-?\d+) (-?\d+) (\w+) populated=(\d)", l)
        if m and m[4] == "0": raw.setdefault((int(m[1]), int(m[2])), {m[3]})  # the first time only: later ones come from disk, with trees of a neighbour
        m = re.search(r"\[t263h\] deco (-?\d+) (-?\d+) (\w+)", l)
        if m: deco[int(m[1]), int(m[2])] = m[3]
        m = re.search(r"genpop\W+pop\w* (-?\d+) (-?\d+)", l)
        if m: order.append((int(m[1]), int(m[2])))
    return raw, deco, order
a, b = load(sys.argv[1]), load(sys.argv[2])
c = a[0].keys() & b[0].keys()
print("raw: only a", len(a[0].keys() - b[0].keys()), "only b", len(b[0].keys() - a[0].keys()), "common", len(c), "different", sum(not (a[0][k] & b[0][k]) or len(a[0][k] | b[0][k]) != 1 for k in c))
c = a[1].keys() & b[1].keys(); d = sorted(k for k in c if a[1][k] != b[1][k])
print("decorated: common", len(c), "different", len(d), d)
o = [(x, y) for x, y in zip(a[2], b[2])]
print("decoration order: ", len(a[2]), len(b[2]), "first difference at", next((i for i, (x, y) in enumerate(o) if x != y), None))

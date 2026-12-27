# mem-1710 (buzon 247): pulls "seed S <line>" fingerprints out of a 1.6.4 gentest netlog, tagging each
# chunk line with the seed whose world produced it (the log order: "seed S spawn" starts a seed).
import re, sys
seed = None
out = set()
for line in open(sys.argv[1], encoding='latin-1'):
    m = re.search(r'\[gentest\] seed (-?\d+) (spawn|stronghold) (.*)', line)
    if m:
        if m.group(2) == 'spawn':
            seed = m.group(1)
        out.add(f'{m.group(1)} {m.group(2)} {m.group(3).strip()}')
        continue
    m = re.search(r'\[gentest\] chunk (-?\d+) (-?\d+) (-?\d+) blocks ([0-9a-f]+) light ([0-9a-f]+)', line)
    if m and seed is not None:
        out.add(f'{seed} chunk {m.group(1)} {m.group(2)} {m.group(3)} {m.group(4)} {m.group(5)}')
for l in sorted(out):
    print(l)

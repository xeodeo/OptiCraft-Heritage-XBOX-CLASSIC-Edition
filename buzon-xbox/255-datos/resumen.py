import re,sys,statistics as st
ph='';D={}
for l in open(sys.argv[1],errors='replace'):
    m=re.search(r'\[vis255\] (begin|end) (\S+)',l)
    if m: ph=m[2] if m[1]=='begin' else ''; continue
    if not ph: continue
    m=re.search(r'visibility=([\d.]+)ms.*submit=([\d.]+)',l)
    if m: D.setdefault(ph,{}).setdefault('vis',[]).append(float(m[1]))
    m=re.search(r'\[xbox.perf\].*?fps=? ?([\d.]+)',l)
    if m: D.setdefault(ph,{}).setdefault('fps',[]).append(float(m[1]))
for p,d in D.items(): print(f'{p:14}',' '.join(f'{k}: n={len(v)} med={st.median(v):.2f} max={max(v):.2f}' for k,v in d.items()))

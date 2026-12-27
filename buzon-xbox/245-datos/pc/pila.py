import sys,re,subprocess,bisect
exe,log=sys.argv[1:]; s=[]
base=int(re.search(r'ImageBase\s+([0-9a-f]+)',subprocess.run(['objdump','-p',exe],capture_output=True,text=True).stdout).group(1),16)
for l in subprocess.run(['nm','-C',exe],capture_output=True,text=True,errors='replace').stdout.splitlines():
    m=re.match(r'([0-9a-f]+) [tT] (.*)',l)
    if m: s.append((int(m[1],16)-base,m[2]))
s.sort(); k=[a for a,_ in s]
for l in open(log,errors='replace'):
    if l[0]=='@': a=int(l[1:],16); i=bisect.bisect(k,a)-1; print('%s+%x'%(s[i][1][:140],a-k[i]) if i>=0 else l.strip())
    elif 'CAIDA' in l: print(l.strip())

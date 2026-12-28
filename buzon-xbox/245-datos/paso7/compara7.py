"""compara7.py A-cable.txt B-cable.txt: lo que manda cada cliente entre orden y orden; el movimiento, contado por tipo"""
import sys,re,difflib
MOV=('quieto','pos','mirada','pos_mirada','montura')
def lee(f):
    r=[['(entrar)',[],{}]]
    for l in open(f,encoding='utf8'):
        q=l[9:].rstrip('\n')
        if q.startswith('--- '): r.append([q[4:],[],{}])
        elif q.startswith('C ') and not q.startswith('C keepalive'):
            n,_,t=q[2:].partition(' ')
            if n in MOV: r[-1][2][n]=r[-1][2].get(n,0)+1
            else: r[-1][1].append(q[2:])
    return r
a,b=lee(sys.argv[1]),lee(sys.argv[2]); d=0
for (o,x,m),(p,y,k) in zip(a,b):
    ig=x==y; d+=not ig; print(('= ' if ig else '* ')+o, ' '.join('%s:%d/%d'%(n,m.get(n,0),k.get(n,0)) for n in MOV if n in m or n in k))
    if ig: [print('      '+z[:110]) for z in x]
    else: [print('    '+z[:130]) for z in difflib.ndiff(x,y) if z[0]!='?']
print('tramos',len(a),len(b),'distintos',d)

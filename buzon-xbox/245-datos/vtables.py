"""python vtables.py mapa.map: nada de los Packet puede estar en OCPROTO (la seccion se descarga con objetos en cola)."""
import re,sys
t=open(sys.argv[1],errors='replace').read(); sec=re.search(r'^ (\d{4}):\S+ (\S+)H OCPROTO ',t,re.M).group(1)
print('OCPROTO',[int(x,16) for x in re.findall(r'^ %s:\S+ (\S+)H OCPROTO'%sec,t,re.M)])
L=[l.split() for l in t.splitlines() if re.match(r' \d{4}:[0-9a-f]{8} +\S+ +[0-9a-f]{8} ',l)]
den=[l for l in L if l[0].startswith(sec+':')]
inl=[l for l in den if 'i' in l[3:5]]
mal=[l for l in den if re.match(r'\?\?(_G|_E|1|_7)',l[1]) and 'Packet' in l[1]]
met=[l for l in den if re.search(r'@Packet\w*\d+\w*@@[UQ]AE|@Packet\w*17@java17@protocol@@[UQ]AE',l[1])]
v=[l for l in L if re.match(r'\?\?_7Packet',l[1])]
print('simbolos en OCPROTO %d; inline o de plantilla %d; vtables, destructores de Packet %d; metodos de Packet %d'%(len(den),len(inl),len(mal),len(met)))
print('vtables de Packet en el mapa %d, secciones %s'%(len(v),sorted({l[0][:4] for l in v})))
for l in L:
    if re.search(r'^\?\?(_G|_7|0|1)Packet\w*17@java17',l[1]): print(l[0],l[1][:60],l[-1])
for l in inl+mal+met: print('MAL',l[0],l[1][:120])

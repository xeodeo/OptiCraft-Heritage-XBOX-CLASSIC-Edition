import sys
from PIL import Image, ImageChops
a,b=(Image.open(x).convert('RGB') for x in sys.argv[1:3])
d=ImageChops.difference(a,b).convert('L'); h=d.histogram(); n=sum(h)
print(a.size,b.size,'pixeles distintos %d de %d (>16: %d) caja %s'%(n-h[0],n,sum(h[17:]),d.getbbox()))

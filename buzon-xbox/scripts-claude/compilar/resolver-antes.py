# mem-1710 (buzon 250): after reverting the IntCache commit on top of the gentest, Minecraft.cpp's
# include block conflicts; keep the gentest's ChunkPosition include, drop IntCache's.
import re, sys
p = sys.argv[1] + '/src/client/Minecraft.cpp'
b = open(p, 'rb').read(); crlf = b'\r\n' in b
s = b.decode('utf-8').replace('\r\n', '\n')
s, n = re.subn(r'<<<<<<< [^\n]*\n#include "net/minecraft/src/IntCache.h"\n#include "net/minecraft/src/ChunkPosition.h"\n=======\n>>>>>>> [^\n]*\n',
               '#include "net/minecraft/src/ChunkPosition.h"\n', s)
assert n == 1 and '<<<<<<<' not in s, n
if crlf: s = s.replace('\n', '\r\n')
open(p, 'wb').write(s.encode('utf-8'))

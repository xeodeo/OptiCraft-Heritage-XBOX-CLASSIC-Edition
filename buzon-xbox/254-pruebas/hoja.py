"""Contact sheet of the captures of prueba1b.py. usage: python -I hoja.py <dir> <out.png> [first last]"""
import glob, os, sys
from PIL import Image, ImageDraw
fs = sorted(glob.glob(os.path.join(sys.argv[1], '*.png')))
if len(sys.argv) > 3: fs = fs[int(sys.argv[3]):int(sys.argv[4]) + 1]
W, H = 640, 480
s = Image.new('RGB', (W * 3, (H + 18) * ((len(fs) + 2) // 3)))
d = ImageDraw.Draw(s)
for i, f in enumerate(fs):
    x, y = i % 3 * W, i // 3 * (H + 18)
    s.paste(Image.open(f).convert('RGB').resize((W, H)), (x, y + 18)); d.text((x + 4, y + 3), os.path.basename(f), 'white')
s.save(sys.argv[2])

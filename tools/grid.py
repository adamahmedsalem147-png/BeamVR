"""python tools/grid.py out.png cols width img... : contact sheet"""
import sys
from PIL import Image
o, c, w = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]); im = [Image.open(p).convert('RGB') for p in sys.argv[4:]]; h = max(int(i.height * w / i.width) for i in im); s = Image.new('RGB', (w * c, h * -(-len(im) // c)))
for k, i in enumerate(im): s.paste(i.resize((w, int(i.height * w / i.width))), (k % c * w, k // c * h))
s.save(o)

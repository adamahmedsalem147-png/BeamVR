import sys
from PIL import Image
n=sys.argv[1:];h=(len(n)+1)//2
w=Image.new("RGB",(1920,600*h))
for i,k in enumerate(n): w.paste(Image.open(f"build/shots/{k}.png").resize((960,600)),((i%2)*960,(i//2)*600))
w.save("build/shots/sheet.png")

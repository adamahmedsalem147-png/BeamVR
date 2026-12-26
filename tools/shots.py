"""Capture preview scenes to PNG: python tools/shots.py main:0.5 wall:2.6 ..."""
import os, subprocess, sys
from PIL import Image
for a in sys.argv[1:]:
    s, t = a.split(":"); out = f"build/shots/{s}.bmp"
    r = subprocess.run([os.path.abspath("build/preview.exe"), "shot", s, t, out, "1280", "800"], capture_output=True, text=True)
    print(r.stdout.strip()[-900:], r.stderr.strip()[-300:], "exit", r.returncode)
    if r.returncode == 0: Image.open(out).convert("RGB").save(out[:-3] + "png")

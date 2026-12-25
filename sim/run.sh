#!/bin/bash
# Look at the screen's pages without a board: pictures in sim/out (needs g++; Python with Pillow for the overview sheet)
set -euo pipefail
cd "$(dirname "$0")"; mkdir -p out; rm -f out/*
g++ -std=c++17 -O2 -Wall -o out/sim sim.cpp ../firmware/van_hub/{ui,art,fonts}.cpp && out/sim out && rm out/sim
python3 - <<'P'
import glob
from PIL import Image, ImageDraw
fs = sorted(glob.glob('out/*.ppm')); n = 4; s = Image.new('RGB', (n * 328 + 8, -(-len(fs) // n) * 190 + 8), (70, 70, 80))
for i, f in enumerate(fs):
    im = Image.open(f); im.save(f[:-3] + 'png'); x, y = 8 + i % n * 328, 8 + i // n * 190; s.paste(im, (x, y + 12)); ImageDraw.Draw(s).text((x, y - 1), f[4:-4], fill='white')
s.save('out/sheet.png')
P
rm out/*.ppm; echo "sim/out/sheet.png"

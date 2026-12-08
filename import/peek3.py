# -*- coding: utf-8 -*-
"""只做分析：复用上一张导出的六边形 png，逐像素核对内部有无透明缝"""
from PIL import Image
import math, glob, os, collections

import sys\nf = sys.argv[1] if len(sys.argv) > 1 else sorted(glob.glob(r"D:\Evil Luce\x64\Release\OutPut\parts\part_*.png"))[-1]
im = Image.open(f).convert("RGBA")
a = im.split()[3]

C = (500.0, 500.0); R = 300.0
ring = [(C[0] + R * math.cos(math.radians(t)), C[1] + R * math.sin(math.radians(t)))
        for t in range(0, 360, 60)]

def inside(x, y):
    s = [ (ring[(i+1)%6][0]-ring[i][0])*(y-ring[i][1]) - (ring[(i+1)%6][1]-ring[i][1])*(x-ring[i][0])
          for i in range(6) ]
    return all(v >= 0 for v in s) or all(v <= 0 for v in s)

holes = 0; inner = 0; holes_at = []; extra = 0
for y in range(120, 881):
    for x in range(120, 881):
        px = a.getpixel((x, y))
        if inside(x + 0.5, y + 0.5):
            inner += 1
            if px == 0:
                holes += 1
                if len(holes_at) < 8: holes_at.append((x, y))
        elif px > 0:
            extra += 1
print("六边形内部像素 %d，其中透明(缝) %d %s" % (inner, holes, holes_at))
print("内部占比 %.2f%%；外部多涂 %d 像素（描边外扩，属正常）" % (100.0*(inner-holes)/inner, extra))

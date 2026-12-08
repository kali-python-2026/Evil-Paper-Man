# -*- coding: utf-8 -*-
import os
from PIL import Image
OUT = r"D:\Evil Luce\import"
im = Image.open(os.path.join(OUT, "cl_01_canvas.png")).convert("RGB")
print("窗口截图", im.size)

# 屏幕 = (8 + ox + x*scale, 31 + oy + y*scale)
OX, OY, S, BX, BY = 252.0, 50.0, 0.878, 8, 31
def at(x, y):
    return im.getpixel((int(BX + OX + x * S), int(BY + OY + y * S)))
print("画布(300,300)绿块上叠参考图 ->", at(300, 300))
print("画布(600,520)蓝条 ->", at(600, 520))
print("画布(850,900)透明处(应露出 42% 红参考图) ->", at(850, 900))
print("画布(720,300)黄条 ->", at(720, 300))

# 顶栏：找按钮边框（描边色 96,104,120 一类），扫 y=29
top = im.crop((0, 31, 900, 31 + 50))
top.save(os.path.join(OUT, "cl_top.png"))
row = [top.getpixel((x, 29)) for x in range(top.width)]
runs = []
prev = None
for x, c in enumerate(row):
    k = "btn" if (abs(c[0]-96) < 40 and abs(c[1]-104) < 45 and abs(c[2]-120) < 45) else "bg"
    if k != prev:
        runs.append((x, k, c)); prev = k
print("边框起点:", [(x, k) for x, k, c in runs][:40])
# 直接找深灰按钮底 46,50,60 的横向范围
def isbtn(c): return abs(c[0]-46) < 8 and abs(c[1]-50) < 8 and abs(c[2]-60) < 8
xs = [x for x in range(top.width) if isbtn(row[x])]
print("按钮底像素范围:", (min(xs), max(xs)) if xs else None)
# 分段
segs = []
if xs:
    s = xs[0]; pr = xs[0]
    for x in xs[1:]:
        if x - pr > 4:
            segs.append((s, pr)); s = x
        pr = x
    segs.append((s, pr))
print("按钮底分段:", segs)

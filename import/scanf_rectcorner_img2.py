# -*- coding: utf-8 -*-
"""框角对比：导出 1:1 角 vs 屏幕 zoom8 角（自动定位绿色框角）"""
import os
from PIL import Image, ImageDraw

OUT = r"D:\Evil Luce\import"
P = r"D:\Evil Luce\x64\Release\OutPut\parts"
EX = os.path.join(P, "part_20261206_125436.png")

im = Image.open(EX).convert("RGBA")
bg = Image.new("RGBA", im.size, (46, 48, 54, 255))
bg.alpha_composite(im)
ex = bg.convert("RGB")

K = 18
c1 = ex.crop((292, 292, 314, 314)).resize((22 * K, 22 * K), Image.NEAREST)

sc = Image.open(os.path.join(OUT, "rectcorner_z8b.png")).convert("RGB")
px = sc.load()
xs, ys = [], []
for y in range(80, 900):
    for x in range(5, sc.width):
        r, g, b = px[x, y]
        if g > 180 and r > 80 and r < 160 and b < 190:
            xs.append(x); ys.append(y)
x0, y0 = min(xs), min(ys)
print("屏幕绿色框 bbox 左上 =", x0, y0)
pad = 120
c2 = sc.crop((x0 - pad, y0 - pad, x0 + pad, y0 + pad))
c2 = c2.resize((c2.width * 2, c2.height * 2), Image.NEAREST)

W = c1.width + c2.width + 60
H = max(c1.height, c2.height) + 60
canvas = Image.new("RGB", (W, H), (30, 30, 34))
canvas.paste(c1, (20, 50))
canvas.paste(c2, (c1.width + 40, 50 + (c1.height - c2.height) // 2))
d = ImageDraw.Draw(canvas)
d.text((20, 22), "EXPORT  (1:1, 18x)", fill=(120, 230, 160))
d.text((c1.width + 40, 22), "SCREEN  zoom 8  (nearest)", fill=(120, 200, 255))
canvas.save(os.path.join(OUT, "rect_corner_cmp.png"))
print("rect_corner_cmp.png", canvas.size)


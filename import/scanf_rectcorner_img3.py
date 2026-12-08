# -*- coding: utf-8 -*-
"""导出宽 12 框的外角 1:1 像素图（灰底，20x）"""
import os
from PIL import Image, ImageDraw

OUT = r"D:\Evil Luce\import"
P = r"D:\Evil Luce\x64\Release\OutPut\parts"
EX = os.path.join(P, "part_20261206_125436.png")

im = Image.open(EX).convert("RGBA")
bg = Image.new("RGBA", im.size, (46, 48, 54, 255))
bg.alpha_composite(im)
ex = bg.convert("RGB")

# 宽 8 框 (300,300)-(700,700) 的左上外角：外沿在 296
K = 20
c = ex.crop((292, 292, 312, 312)).resize((20 * K, 20 * K), Image.NEAREST)
canvas = Image.new("RGB", (c.width + 40, c.height + 56), (30, 30, 34))
canvas.paste(c, (20, 44))
ImageDraw.Draw(canvas).text((20, 18), "EXPORT corner  (1000x1000, 20x)", fill=(120, 230, 160))
canvas.save(os.path.join(OUT, "rect_corner_export.png"))
print("rect_corner_export.png", canvas.size)

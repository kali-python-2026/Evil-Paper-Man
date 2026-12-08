# -*- coding: utf-8 -*-
"""把导出的 1px 线端头按「一个像素 = 24 个屏幕像素」放大，画上网格"""
import os
from PIL import Image, ImageDraw, ImageFont

OUT = r"D:\Evil Luce\import"
SRC = r"D:\Evil Luce\x64\Release\OutPut\parts\part_20261206_123951.png"
Z = 24
im = Image.open(SRC).convert("RGBA")


def tile(x0, y0, w, h):
    crop = im.crop((x0, y0, x0 + w, y0 + h))
    bg = Image.new("RGB", (w, h), (255, 255, 255))
    bg.paste(crop, (0, 0), crop)
    big = bg.resize((w * Z, h * Z), Image.NEAREST)
    d = ImageDraw.Draw(big)
    for i in range(w + 1):
        d.line([(i * Z, 0), (i * Z, h * Z)], fill=(200, 205, 215))
    for j in range(h + 1):
        d.line([(0, j * Z), (w * Z, j * Z)], fill=(200, 205, 215))
    return big


a = tile(596, 394, 12, 12)     # 45° 线终点 (600,400)，来自 thin2 的导出
b_img = Image.open(r"D:\Evil Luce\x64\Release\OutPut\parts\part_20261206_123816.png").convert("RGBA")


def tile2(x0, y0, w, h):
    crop = b_img.crop((x0, y0, x0 + w, y0 + h))
    bg = Image.new("RGB", (w, h), (255, 255, 255))
    bg.paste(crop, (0, 0), crop)
    big = bg.resize((w * Z, h * Z), Image.NEAREST)
    d = ImageDraw.Draw(big)
    for i in range(w + 1):
        d.line([(i * Z, 0), (i * Z, h * Z)], fill=(200, 205, 215))
    for j in range(h + 1):
        d.line([(0, j * Z), (w * Z, j * Z)], fill=(200, 205, 215))
    return big


b = tile2(693, 294, 12, 12)    # 横线右端 (700,300)，实际落在 y=299
try:
    f = ImageFont.truetype(r"D:\Evil Luce\x64\Release\OutPut\resources\Font\SmileySans-Oblique.ttf", 26)
except Exception:
    f = ImageFont.load_default()
W = a.width * 2 + 30
H = a.height + 46
c = Image.new("RGB", (W, H), (245, 246, 249))
c.paste(a, (10, 40))
c.paste(b, (a.width + 20, 40))
d = ImageDraw.Draw(c)
d.text((12, 8), "45° 1px 终点 (600,400)", font=f, fill=(40, 44, 52))
d.text((a.width + 22, 8), "横线 1px 右端 (700,300)", font=f, fill=(40, 44, 52))
c.save(os.path.join(OUT, "thin_pixels.png"))
print("ok", c.size)

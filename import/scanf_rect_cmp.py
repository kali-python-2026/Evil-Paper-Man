# -*- coding: utf-8 -*-
"""三格对比：矩形+填充 / 拖动中 / 拖完"""
import os
from PIL import Image, ImageDraw, ImageFont

OUT = r"D:\Evil Luce\import"
BOX = (268, 94, 1131, 957)
S = 460
names = [("rect_1_filled.png", "D 矩形 → F 填充"),
         ("rect_2_dragging.png", "M 按住拖动（黄框=正在动）"),
         ("rect_2_moved.png", "松手：色块落到新位置")]
imgs = [Image.open(os.path.join(OUT, n)).crop(BOX).resize((S, S), Image.NEAREST) for n, _ in names]
W = S * 3 + 16 * 4
H = S + 52
c = Image.new("RGB", (W, H), (24, 26, 30))
try:
    f = ImageFont.truetype(r"D:\Evil Luce\x64\Release\OutPut\resources\Font\SmileySans-Oblique.ttf", 24)
except Exception:
    f = ImageFont.load_default()
d = ImageDraw.Draw(c)
for i, (im, (_, label)) in enumerate(zip(imgs, names)):
    x = 16 + i * (S + 16)
    c.paste(im, (x, 44))
    d.text((x + 4, 10), label, font=f, fill=(230, 235, 245))
c.save(os.path.join(OUT, "rect_move_compare.png"))
print("ok", c.size)

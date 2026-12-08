# -*- coding: utf-8 -*-
"""把 原样 / 拖动中 / 落位 三张抓窗拼成一张对比图"""
import os
from PIL import Image, ImageDraw, ImageFont

OUT = r"D:\Evil Luce\import"
FONT = r"D:\Evil Luce\x64\Release\OutPut\resources\Font\SmileySans-Oblique.ttf"
BOX = (460, 290, 950, 760)   # 抓窗图里的画布局部（含标题栏偏移）
items = [("pixmove_00_before.png", "原样：D 画框 + 框内填充 / 直线 / 空心矩形"),
         ("pixmove_01_dragging.png", "M 在框里拖：整块跟着走，黄虚线是选区"),
         ("pixmove_02_done.png", "松手：整块右移 59、下移 1，框原地不动")]

tiles = []
for fn, cap in items:
    im = Image.open(os.path.join(OUT, fn)).convert("RGB").crop(BOX)
    tiles.append((im, cap))

w, h = tiles[0][0].size
pad, cap_h = 12, 34
W = w * len(tiles) + pad * (len(tiles) + 1)
H = h + cap_h + pad * 2
canvas = Image.new("RGB", (W, H), (24, 26, 30))
d = ImageDraw.Draw(canvas)
font = ImageFont.truetype(FONT, 22) if os.path.exists(FONT) else ImageFont.load_default()
for i, (im, cap) in enumerate(tiles):
    x = pad + i * (w + pad)
    canvas.paste(im, (x, pad + cap_h))
    d.text((x + 2, pad + 4), cap, font=font, fill=(235, 240, 250))
    d.rectangle([x - 1, pad + cap_h - 1, x + w, pad + cap_h + h], outline=(70, 76, 88))
canvas.save(os.path.join(OUT, "pixmove_cmp.png"))
print("ok", canvas.size)

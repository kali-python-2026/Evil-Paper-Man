# -*- coding: utf-8 -*-
"""橡皮 三格对比：原样 / 擦到一半（白色方框是笔刷）/ 擦完（含框边被擦出缺口）"""
import os
from PIL import Image, ImageDraw, ImageFont

OUT = r"D:\Evil Luce\import"
FONT = r"D:\Evil Luce\x64\Release\OutPut\resources\Font\SmileySans-Oblique.ttf"
BOX = (460, 290, 950, 760)
items = [("erase_00_before.png", "原样：D 框 + F 填充 + L 红线"),
         ("erase_01_band_dragging.png", "X 橡皮按住擦，白方框 = 会擦掉的格子"),
         ("erase_02_frame_done.png", "擦完：中间一条擦透（透明），上框边也被啃掉一段")]

tiles = [(Image.open(os.path.join(OUT, f)).convert("RGB").crop(BOX), c) for f, c in items]
w, h = tiles[0][0].size
pad, cap_h = 12, 34
W = w * len(tiles) + pad * (len(tiles) + 1)
H = h + cap_h + pad * 2
canvas = Image.new("RGB", (W, H), (24, 26, 30))
d = ImageDraw.Draw(canvas)
font = ImageFont.truetype(FONT, 21) if os.path.exists(FONT) else ImageFont.load_default()
for i, (im, cap) in enumerate(tiles):
    x = pad + i * (w + pad)
    canvas.paste(im, (x, pad + cap_h))
    d.text((x + 2, pad + 4), cap, font=font, fill=(235, 240, 250))
    d.rectangle([x - 1, pad + cap_h - 1, x + w, pad + cap_h + h], outline=(70, 76, 88))
canvas.save(os.path.join(OUT, "erase_cmp.png"))
print("ok", canvas.size)

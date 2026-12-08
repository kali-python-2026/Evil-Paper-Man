# -*- coding: utf-8 -*-
"""拼对比图：方头 vs 圆头（宽 8 端头），以及 zoom 8 下 1px 斜线端头特写"""
import os
from PIL import Image, ImageDraw

OUT = r"D:\Evil Luce\import"
P = r"D:\Evil Luce\x64\Release\OutPut\parts"
SQ = os.path.join(P, "part_20261206_124924.png")
RD = os.path.join(P, "part_20261206_124926.png")

# 透明底铺灰，方便看
def flat(im, bg=(46, 46, 50)):
    base = Image.new("RGBA", im.size, bg + (255,))
    base.alpha_composite(im.convert("RGBA"))
    return base.convert("RGB")


sq = flat(Image.open(SQ))
rd = flat(Image.open(RD))

K = 14
c1 = sq.crop((190, 690, 216, 710)).resize((26 * K, 20 * K), Image.NEAREST)
c2 = rd.crop((190, 690, 216, 710)).resize((26 * K, 20 * K), Image.NEAREST)

W = c1.width * 2 + 60
H = c1.height + 90
canvas = Image.new("RGB", (W, H), (30, 30, 34))
canvas.paste(c1, (20, 64))
canvas.paste(c2, (c1.width + 40, 64))
d = ImageDraw.Draw(canvas)
d.text((20, 24), "SQUARE end  (C = square, default)", fill=(120, 230, 160))
d.text((c1.width + 40, 24), "ROUND end  (old behaviour)", fill=(240, 160, 120))
canvas.save(os.path.join(OUT, "caps_crop_cmp.png"))
print("caps_crop_cmp.png", canvas.size)

# zoom 8 屏幕截图里 1px 45° 线的端头特写
sc = Image.open(os.path.join(OUT, "caps_z8.png")).convert("RGB")
tip = sc.crop((560, 130, 720, 260)).resize((160 * 4, 130 * 4), Image.NEAREST)
tip.save(os.path.join(OUT, "caps_z8_tip.png"))
print("caps_z8_tip.png", tip.size)

# 1px 横线放大导出（12x）看方头
c3 = sq.crop((490, 296, 512, 304)).resize((22 * 16, 8 * 16), Image.NEAREST)
c3.save(os.path.join(OUT, "caps_1px_left.png"))
print("caps_1px_left.png", c3.size)

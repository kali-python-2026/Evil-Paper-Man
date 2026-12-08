# -*- coding: utf-8 -*-
"""2cm / 3cm 后退量对照：平视该几乎看不见、仰视该有一圈薄暗边。"""
import numpy as np
from PIL import Image, ImageDraw, ImageFont

F = "C:\\Windows\\Fonts\\msyh.ttc"
f22 = ImageFont.truetype(F, 22)

def L(p):
    return np.asarray(Image.open(p).convert("RGB"), np.float32)

regions = {"整体": (8, 8, 1928, 1111), "头": (830, 430, 1030, 660), "裙摆": (840, 700, 1060, 940)}
base = {"mid": L("D:\\Luce\\import\\b1_mid.jpg"), "up": L("D:\\Luce\\import\\b1_up.jpg")}
for dz in ("002", "003"):
    for t in ("mid", "up"):
        cur = L("D:\\Luce\\import\\d_%s_%s.jpg" % (dz, t))
        s = []
        for k, b in regions.items():
            d = np.abs(cur[b[1]:b[3], b[0]:b[2]] - base[t][b[1]:b[3], b[0]:b[2]]).mean(axis=2)
            s.append("%s %5.2f" % (k, d.mean()))
        print(dz, t, "|", "  ".join(s))

# 视觉对照：仰视下 2cm / 3cm 的头部与裙摆
boxes = [("头部", (860, 450, 1010, 640), 3), ("裙摆", (860, 780, 1020, 940), 3)]
rows = []
for name, b, s in boxes:
    tiles = []
    for dz, lab in (("002", "2cm"), ("003", "3cm")):
        im = Image.open("D:\\Luce\\import\\d_%s_up.jpg" % dz).convert("RGB").crop(b)
        tiles.append(im.resize((im.width * s, im.height * s), Image.NEAREST))
    w, h = tiles[0].size
    t = Image.new("RGB", (w * 2 + 24, h + 36), (255, 255, 255))
    t.paste(tiles[0], (8, 36)); t.paste(tiles[1], (w + 16, 36))
    d = ImageDraw.Draw(t)
    d.text((8, 6), "%s 后退 2cm" % name, font=f22, fill=(30, 30, 30))
    d.text((w + 16, 6), "%s 后退 3cm" % name, font=f22, fill=(30, 30, 30))
    rows.append(t)
W = max(r.width for r in rows); H = sum(r.height for r in rows) + 20
z = Image.new("RGB", (W, H), (255, 255, 255))
y = 0
for r in rows:
    z.paste(r, (0, y)); y += r.height + 10
z.save("D:\\Luce\\import\\d_cmp.png")
print(z.size)

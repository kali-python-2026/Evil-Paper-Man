# -*- coding: utf-8 -*-
"""三联 + 头部/裙摆放大，量补面层到底画出来了没有。"""
import numpy as np
from PIL import Image, ImageDraw, ImageFont

F = "C:\\Windows\\Fonts\\msyh.ttc"
f22 = ImageFont.truetype(F, 22)

def shot(t):
    return Image.open("D:\\Luce\\import\\b2_%s.jpg" % t).convert("RGB")

mid, up, dn = shot("mid"), shot("up"), shot("down")

# 1) 三联整图
W, H = 640, 400
tiles = []
for im, lab in ((mid, "平视 φ=0"), (up, "仰视 φ=+30°"), (dn, "俯视 φ=-30°")):
    c = im.crop((8, 8, 1928, 1111)).resize((W, int(W * 1103 / 1920)), Image.LANCZOS)
    t = Image.new("RGB", (W, c.height + 30), (255, 255, 255))
    ImageDraw.Draw(t).text((8, 4), lab, font=f22, fill=(30, 30, 30))
    t.paste(c, (0, 30))
    tiles.append(t)
out = Image.new("RGB", (W * 3 + 20, tiles[0].height + 16), (250, 250, 250))
for i, t in enumerate(tiles):
    out.paste(t, (i * (W + 10), 8))
out.save("D:\\Luce\\import\\b2_three.png")

# 2) 局部 4 倍：帽檐 / 下巴 / 裙摆
boxes = [("帽檐内侧", (860, 440, 1000, 540)), ("下巴+领口", (880, 540, 990, 640)),
         ("裙摆下缘", (860, 780, 1010, 920))]
rows = []
for name, b in boxes:
    a = up.crop(b); m = mid.crop(b)
    s = 4
    a = a.resize((a.width * s, a.height * s), Image.NEAREST)
    m = m.resize((m.width * s, m.height * s), Image.NEAREST)
    w, h = a.width, a.height
    t = Image.new("RGB", (w * 2 + 24, h + 36), (255, 255, 255))
    t.paste(a, (8, 36)); t.paste(m, (w + 16, 36))
    d = ImageDraw.Draw(t)
    d.text((8, 6), "%s  仰视(补面ON)" % name, font=f22, fill=(160, 40, 40))
    d.text((w + 16, 6), "平视(补面OFF)", font=f22, fill=(40, 90, 160))
    rows.append(t)
W = max(r.width for r in rows); H = sum(r.height for r in rows) + 20
z = Image.new("RGB", (W, H), (255, 255, 255))
y = 0
for r in rows:
    z.paste(r, (0, y)); y += r.height + 10
z.save("D:\\Luce\\import\\b2_zoom.png")

# 3) 量化：仰视 vs 平视，只在"补面应该出现"的三块区域里看差多大
def diff(a, b, box):
    x = np.asarray(a.crop(box), np.float32); y = np.asarray(b.crop(box), np.float32)
    return float(np.abs(x - y).mean())
for name, b in boxes:
    print("%-10s 平均差 %5.2f/255" % (name, diff(up, mid, b)))
print("three", out.size, "zoom", z.size)

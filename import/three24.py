# -*- coding: utf-8 -*-
"""m24 交付图：三联（平/仰/俯）+ 仰视头部·裙摆放大 + 顶栏性能读数裁切。"""
import numpy as np
from PIL import Image, ImageDraw, ImageFont

F = "C:\\Windows\\Fonts\\msyh.ttc"
f22 = ImageFont.truetype(F, 22)
f16 = ImageFont.truetype(F, 16)


def load(t):
    return Image.open("D:\\Luce\\import\\m24_%s.jpg" % t).convert("RGB")


mid, up, dn = load("mid"), load("up"), load("down")

# ---- 三联 ----
W = 640
tiles = []
for im, lab, col in ((mid, "平视 φ=0", (30, 30, 30)),
                     (up, "仰视 φ=+30°（补面层露出板厚）", (170, 40, 40)),
                     (dn, "俯视 φ=-30°（补面被正片完全挡住）", (40, 90, 170))):
    c = im.crop((8, 8, 1928, 1111)).resize((W, int(W * 1103 / 1920)), Image.LANCZOS)
    t = Image.new("RGB", (W, c.height + 34), (255, 255, 255))
    d = ImageDraw.Draw(t)
    d.text((8, 6), lab, font=f22, fill=col)
    t.paste(c, (0, 34))
    tiles.append(t)
out = Image.new("RGB", (W * 3 + 20, tiles[0].height + 16), (248, 248, 248))
for i, t in enumerate(tiles):
    out.paste(t, (i * (W + 10), 8))
out.save("D:\\Luce\\import\\m24_three.png")

# ---- 仰视 / 平视 局部 3 倍 ----
boxes = [("下巴底·领口", (880, 530, 1000, 650)), ("帽檐内侧", (860, 445, 1010, 570)),
         ("裙摆下缘", (860, 790, 1020, 930))]
rows = []
for name, b in boxes:
    a = up.crop(b); m = mid.crop(b); s = 3
    a = a.resize((a.width * s, a.height * s), Image.NEAREST)
    m = m.resize((m.width * s, m.height * s), Image.NEAREST)
    w, h = a.size
    t = Image.new("RGB", (w * 2 + 24, h + 34), (255, 255, 255))
    t.paste(a, (8, 34)); t.paste(m, (w + 16, 34))
    d = ImageDraw.Draw(t)
    d.text((8, 4), "%s 仰视" % name, font=f22, fill=(170, 40, 40))
    d.text((w + 16, 4), "平视", font=f22, fill=(40, 90, 170))
    rows.append(t)
Wz = max(r.width for r in rows); Hz = sum(r.height for r in rows) + 20
z = Image.new("RGB", (Wz, Hz), (255, 255, 255))
y = 0
for r in rows:
    z.paste(r, (0, y)); y += r.height + 10
z.save("D:\\Luce\\import\\m24_zoom.png")

# ---- 顶栏读数 ----
bar = up.crop((0, 0, 700, 26)).resize((1400, 52), Image.LANCZOS)
bar.save("D:\\Luce\\import\\m24_bar.png")

# ---- 量化：补面层在三种视角下的贡献（相对"关掉补面"的基线 b1）----
base = {"mid": np.asarray(Image.open("D:\\Luce\\import\\b1_mid.jpg").convert("RGB"), np.float32),
        "up": np.asarray(Image.open("D:\\Luce\\import\\b1_up.jpg").convert("RGB"), np.float32)}
for t in ("mid", "up"):
    cur = np.asarray(load(t), np.float32)
    for k, b in (("头", (830, 430, 1030, 660)), ("裙摆", (840, 700, 1060, 940))):
        d = np.abs(cur[b[1]:b[3], b[0]:b[2]] - base[t][b[1]:b[3], b[0]:b[2]]).mean(axis=2)
        print("m24 %s %s 平均差 %.2f" % (t, k, d.mean()))
print(out.size, z.size)


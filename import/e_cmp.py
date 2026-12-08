# -*- coding: utf-8 -*-
"""2cm vs 6cm：内侧带到底该多厚。"""
from PIL import Image, ImageDraw, ImageFont
F = "C:\\Windows\\Fonts\\msyh.ttc"; f = ImageFont.truetype(F, 22)

pairs = [("2cm（默认·纸板厚度）", "D:\\Luce\\import\\m24_up.jpg"),
         ("6cm（夸张·更像真内侧）", "D:\\Luce\\import\\e_006_up.jpg")]
boxes = [("帽檐", (865, 450, 1005, 560), 4), ("裙摆", (870, 800, 1015, 930), 4)]
rows = []
for name, b, s in boxes:
    tiles = []
    for lab, path in pairs:
        im = Image.open(path).convert("RGB").crop(b)
        tiles.append(im.resize((im.width * s, im.height * s), Image.NEAREST))
    w, h = tiles[0].size
    t = Image.new("RGB", (w * 2 + 24, h + 36), (255, 255, 255))
    t.paste(tiles[0], (8, 36)); t.paste(tiles[1], (w + 16, 36))
    d = ImageDraw.Draw(t)
    d.text((8, 6), "%s  %s" % (name, pairs[0][0]), font=f, fill=(30, 30, 30))
    d.text((w + 16, 6), "%s  %s" % (name, pairs[1][0]), font=f, fill=(150, 60, 30))
    rows.append(t)
W = max(r.width for r in rows); H = sum(r.height for r in rows) + 20
z = Image.new("RGB", (W, H), (255, 255, 255)); y = 0
for r in rows:
    z.paste(r, (0, y)); y += r.height + 10
z.save("D:\\Luce\\import\\e_cmp.png")
print(z.size)

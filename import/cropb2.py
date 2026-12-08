# -*- coding: utf-8 -*-
from PIL import Image, ImageDraw, ImageFont
F = "C:\\Windows\\Fonts\\msyh.ttc"; f = ImageFont.truetype(F, 22)

def crop(p, box, s=2):
    im = Image.open(p).convert("RGB")
    c = im.crop(box)
    return c.resize((c.width * s, c.height * s), Image.LANCZOS)

mid = "D:\\Luce\\import\\b2_mid.jpg"; up = "D:\\Luce\\import\\b2_up.jpg"
groups = [("头/帽檐内侧", (820, 430, 1060, 700)), ("裙摆下缘", (830, 700, 1080, 940))]
rows = []
for name, box in groups:
    a = crop(up, box); b = crop(mid, box)
    w = max(a.width, b.width) + 20; h = a.height + 44
    tile = Image.new("RGB", (w * 2, h), (250, 250, 250))
    tile.paste(a, (10, 40)); tile.paste(b, (w + 10, 40))
    d = ImageDraw.Draw(tile)
    d.text((10, 8), name + "  仰视 φ=+30°（有补面）", font=f, fill=(20, 60, 160))
    d.text((w + 10, 8), "平视 φ=0（应看不到）", font=f, fill=(140, 40, 40))
    rows.append(tile)

W = max(r.width for r in rows); H = sum(r.height for r in rows) + 10
out = Image.new("RGB", (W, H), (250, 250, 250))
y = 0
for r in rows:
    out.paste(r, (0, y)); y += r.height + 10
out.save("D:\\Luce\\import\\b2_crop.png")
print(out.size)


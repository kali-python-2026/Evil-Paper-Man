from PIL import Image, ImageDraw, ImageFont
f = "C:/Windows/Fonts/msyh.ttc"
box = (700, 350, 910, 700)
names = [("m15_front", "反解（旧）"), ("m16_front", "竖板（新）"),
         ("m15_up", "反解仰视"), ("m16_up", "竖板仰视"),
         ("m15_down", "反解俯视"), ("m16_down", "竖板俯视")]
tiles = []
for name, label in names:
    im = Image.open("D:/Evil Luce/import/%s.jpg" % name).crop(box).resize((210, 350), Image.LANCZOS)
    tiles.append((im, label))
cols, rows = 3, 2
W = 210 * cols + 12 * (cols + 1)
H = (350 + 40) * rows + 12
out = Image.new("RGB", (W, H), (20, 20, 24))
d = ImageDraw.Draw(out)
ft = ImageFont.truetype(f, 22)
for i, (im, lab) in enumerate(tiles):
    c, r = i % cols, i // cols
    x = 12 + c * (210 + 12)
    y = 12 + r * (350 + 40)
    out.paste(im, (x, y))
    d.text((x + 44, y + 352), lab, font=ft, fill=(235, 235, 235))
out.save("D:/Evil Luce/import/m16_ab.png")
print("ok", out.size)

from PIL import Image, ImageDraw, ImageFont
f = "C:/Windows/Fonts/msyh.ttc"
box = (700, 370, 910, 710)
names = [("m15_front", "正视"), ("m15_up", "仰视"), ("m15_down", "俯视")]
tiles = []
for name, label in names:
    im = Image.open("D:/Evil Luce/import/%s.jpg" % name).crop(box).resize((252, 408), Image.LANCZOS)
    tiles.append((im, label))
W = 252 * 3 + 40
H = 408 + 56
out = Image.new("RGB", (W, H), (24, 24, 28))
d = ImageDraw.Draw(out)
ft = ImageFont.truetype(f, 26)
for i, (im, lab) in enumerate(tiles):
    x = 10 + i * (252 + 10)
    out.paste(im, (x, 10))
    d.text((x + 92, 424), lab, font=ft, fill=(240, 240, 240))
out.save("D:/Evil Luce/import/m15_three.png")
print("ok", out.size)

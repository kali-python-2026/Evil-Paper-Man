from PIL import Image, ImageDraw, ImageFont
A = r"D:\Evil Luce\import\m12_v3.jpg"      # 俯视
B = r"D:\Evil Luce\import\m12_v3b.jpg"     # 仰视
box = (645, 320, 880, 735)
w, h = 400, 700
ia = Image.open(A).crop(box).resize((w, h))
ib = Image.open(B).crop(box).resize((w, h))
out = Image.new("RGB", (w * 2 + 14, h + 54), (26, 26, 26))
out.paste(ia, (0, 54))
out.paste(ib, (w + 14, 54))
d = ImageDraw.Draw(out)
f = ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc", 26)
d.text((10, 12), "俯视  phi = -35°", font=f, fill=(255, 220, 90))
d.text((w + 24, 12), "仰视  phi = +35°", font=f, fill=(255, 220, 90))
d.text((0, 0), "", font=f, fill=(255, 255, 255))
out.save(r"D:\Evil Luce\import\m12_tilt_pair.jpg", quality=95)
print(out.size)

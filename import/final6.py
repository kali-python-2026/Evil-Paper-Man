from PIL import Image, ImageDraw, ImageFont
f = ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc", 26)
box = (628, 300, 908, 720)
tiles = [(r"D:\Evil Luce\import\m12_v2.jpg", "改前  方片 1:2  →  横向压扁 25%"),
         (r"D:\Evil Luce\import\m13_front.jpg", "改后  方片 2:3  与格子同比")]
w, h = 440, 660
out = Image.new("RGB", (w * 2 + 12, h + 54), (26, 26, 26))
for i, (fp, lb) in enumerate(tiles):
    out.paste(Image.open(fp).crop(box).resize((w, h)), (i * (w + 12), 54))
d = ImageDraw.Draw(out)
fl = ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc", 24)
for i, (fp, lb) in enumerate(tiles):
    d.text((i * (w + 12) + 8, 14), lb, font=fl, fill=(255, 220, 90))
out.save(r"D:\Evil Luce\import\m13_ab.jpg", quality=95)
print(out.size)

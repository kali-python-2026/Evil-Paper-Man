from PIL import Image, ImageDraw, ImageFont
f = ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc", 26)
box = (628, 300, 908, 720); w, h = 320, 480
tiles = [(r"D:\Evil Luce\import\m13_front.jpg", "正视 phi=0"),
         (r"D:\Evil Luce\import\m13_down.jpg", "俯视 phi=-35"),
         (r"D:\Evil Luce\import\m13_up.jpg", "仰视 phi=+35")]
out = Image.new("RGB", (w * 3 + 16, h + 54), (26, 26, 26))
for i, (fp, lb) in enumerate(tiles):
    out.paste(Image.open(fp).crop(box).resize((w, h)), (i * (w + 8), 54))
d = ImageDraw.Draw(out)
for i, (fp, lb) in enumerate(tiles):
    d.text((i * (w + 8) + 8, 12), lb, font=f, fill=(255, 220, 90))
out.save(r"D:\Evil Luce\import\m13_three.jpg", quality=95)
Image.open(r"D:\Evil Luce\import\m13_front.jpg").crop((640, 330, 890, 690)).resize((580, 834)).save(r"D:\Evil Luce\import\m13_face.jpg", quality=95)
print(out.size)

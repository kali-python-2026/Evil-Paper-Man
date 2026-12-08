from PIL import Image, ImageDraw, ImageFont
f = ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc", 26)
box = (630, 315, 900, 745); w, h = 320, 730
tiles = [(r"D:\Evil Luce\import\m12_v2.jpg", "正视 phi=0"),
         (r"D:\Evil Luce\import\m12_m2.jpg", "俯视 phi=-35"),
         (r"D:\Evil Luce\import\m12_p2.jpg", "仰视 phi=+35")]
out = Image.new("RGB", (w * 3 + 16, h + 54), (26, 26, 26))
for i, (fp, lb) in enumerate(tiles):
    out.paste(Image.open(fp).crop(box).resize((w, h)), (i * (w + 8), 54))
d = ImageDraw.Draw(out)
for i, (fp, lb) in enumerate(tiles):
    d.text((i * (w + 8) + 8, 12), lb, font=f, fill=(255, 220, 90))
out.save(r"D:\Evil Luce\import\m12_three.jpg", quality=95)
Image.open(r"D:\Evil Luce\import\m12_v2.jpg").crop((620, 315, 910, 745)).resize((580, 860)).save(r"D:\Evil Luce\import\m12_face.jpg", quality=95)
print(out.size)

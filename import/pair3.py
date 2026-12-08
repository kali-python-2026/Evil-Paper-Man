from PIL import Image, ImageDraw, ImageFont
files = [r"D:\Evil Luce\import\m12_m.jpg", r"D:\Evil Luce\import\m12_p.jpg"]
labels = ["fan shi  phi=-35", "yang shi  phi=+35"]
box = (645, 320, 880, 735); w, h = 400, 700
out = Image.new("RGB", (w * 2 + 14, h + 54), (26, 26, 26))
for i, (fp, lb) in enumerate(zip(files, labels)):
    im = Image.open(fp).crop(box).resize((w, h))
    out.paste(im, (i * (w + 14), 54))
d = ImageDraw.Draw(out)
f = ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc", 26)
d.text((10, 12), "俯视 phi = -35°", font=f, fill=(255, 220, 90))
d.text((w + 24, 12), "仰视 phi = +35°", font=f, fill=(255, 220, 90))
out.save(r"D:\Evil Luce\import\m12_tilt2.jpg", quality=95)
print(out.size)

from PIL import Image
a = Image.open(r"D:\Evil Luce\import\m12_v3.jpg")
b = Image.open(r"D:\Evil Luce\import\m12_v3b.jpg")
box = (640, 320, 880, 740)
w, h = 360, 630
ia = a.crop(box).resize((w, h))
ib = b.crop(box).resize((w, h))
out = Image.new("RGB", (w * 2 + 10, h), (80, 80, 80))
out.paste(ia, (0, 0))
out.paste(ib, (w + 10, 0))
out.save(r"D:\Evil Luce\import\m12_pair.jpg", quality=94)
print(out.size)

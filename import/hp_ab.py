from PIL import Image, ImageDraw
import os

p = r"D:\Evil Luce\import"
a = Image.open(os.path.join(p, "hp30_bar.png")).crop((170, 20, 700, 200))   # 生命值 30
b = Image.open(os.path.join(p, "tip_bar.png")).crop((170, 20, 700, 200))    # 生命值 75

W = 530
out = Image.new("RGB", (W, 180 * 2 + 60), (24, 24, 28))
d = ImageDraw.Draw(out)
d.text((8, 6), "HP 30 / 100  ->  pink ends at 30%", fill=(255, 210, 210))
out.paste(a, (0, 24))
d.text((8, 214), "HP 75 / 100  ->  pink ends at 75%", fill=(255, 210, 210))
out.paste(b, (0, 232))
out.save(os.path.join(p, "hp_ab.png"))
print("ok")

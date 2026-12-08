# -*- coding: utf-8 -*-
import os
from PIL import Image

OUT = r"D:\Evil Luce\import"
BOX = (268, 94, 1131, 957)      # 窗口截图里的画布区域
names = ["fill_demo_0_wire.png", "fill_demo_1_done.png"]
crops = [Image.open(os.path.join(OUT, n)).crop(BOX).resize((520, 520), Image.NEAREST) for n in names]

W, H = 520 * 2 + 24, 520 + 44
canvas = Image.new("RGB", (W, H), (26, 28, 32))
canvas.paste(crops[0], (0, 44))
canvas.paste(crops[1], (544, 44))
from PIL import ImageDraw, ImageFont
d = ImageDraw.Draw(canvas)
try:
    f = ImageFont.truetype(r"D:\Evil Luce\x64\Release\OutPut\resources\Font\SmileySans-Oblique.ttf", 26)
except Exception:
    f = ImageFont.load_default()
d.text((10, 8), "线框（墙）", font=f, fill=(255, 255, 255))
d.text((554, 8), "F 填充：点 3 下灌 3 块", font=f, fill=(255, 255, 255))
canvas.save(os.path.join(OUT, "fill_demo_compare.png"))
print("ok", canvas.size)

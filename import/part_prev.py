# -*- coding: utf-8 -*-
from PIL import Image
import glob, os
f = sorted(glob.glob(r"D:\Evil Luce\x64\Release\OutPut\parts\part_*.png"))[-1]
im = Image.open(f).convert("RGBA")
bg = Image.new("RGBA", im.size, (60, 60, 66, 255))
bg.alpha_composite(im)
bg.convert("RGB").resize((500, 500)).save(r"D:\Evil Luce\import\part_preview.png")
print(os.path.basename(f), im.size, im.mode, os.path.getsize(f), "B")
print("bbox 非透明:", im.split()[3].getbbox())

# -*- coding: utf-8 -*-
from PIL import Image

def prev(src, dst, bg=(60, 62, 68), size=(520, 520)):
    im = Image.open(src).convert("RGBA")
    b = Image.new("RGBA", im.size, bg + (255,))
    b.alpha_composite(im)
    b.convert("RGB").resize(size).save(dst)
    print(dst)

prev(r"D:\Evil Luce\x64\Release\OutPut\parts\part_20261206_081535.png", r"D:\Evil Luce\import\curve_ring.png")
prev(r"D:\Evil Luce\x64\Release\OutPut\parts\part_20261206_081523.png", r"D:\Evil Luce\import\curve_thick.png")

# 椭圆环那一张：放大接缝处 (300,400) 看两条曲线接得上不上
im = Image.open(r"D:\Evil Luce\x64\Release\OutPut\parts\part_20261206_081535.png").convert("RGBA")
b = Image.new("RGBA", im.size, (60, 62, 68, 255)); b.alpha_composite(im)
b.convert("RGB").crop((250, 340, 360, 460)).resize((440, 480), Image.NEAREST).save(r"D:\Evil Luce\import\curve_joint.png")
print("接缝放大完成")

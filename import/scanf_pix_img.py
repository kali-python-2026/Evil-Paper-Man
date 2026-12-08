# -*- coding: utf-8 -*-
"""zoom 8 屏幕上 1px 斜线端头特写（看方块像素）"""
import os
from PIL import Image, ImageDraw

OUT = r"D:\Evil Luce\import"
sc = Image.open(os.path.join(OUT, "pix_z8.png")).convert("RGB")
# 左上端头在 (700,168) 附近
crop = sc.crop((686, 156, 766, 216))
K = 5
big = crop.resize((crop.width * K, crop.height * K), Image.NEAREST)
big.save(os.path.join(OUT, "pix_z8_tip.png"))
print("pix_z8_tip.png", big.size)

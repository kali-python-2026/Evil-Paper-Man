# -*- coding: utf-8 -*-
"""量 align5 前后两张图里 红色带 的 bbox（全图扫描）"""
import os
from PIL import Image

OUT = r"D:\Evil Luce\import"


def bbox(path, pred):
    im = Image.open(os.path.join(OUT, path)).convert("RGB")
    px = im.load()
    xs, ys = [], []
    for y in range(300, 600):
        for x in range(0, 1380):
            r, g, b = px[x, y]
            if pred(r, g, b):
                xs.append(x); ys.append(y)
    if not xs:
        return None
    return min(xs), min(ys), max(xs), max(ys)


A = bbox("align5_before.png", lambda r, g, b: 100 < r < 175 and 30 < g < 80 and 30 < b < 85)
B = bbox("align5_after.png", lambda r, g, b: r > 200 and g < 120 and b < 120)
print("画前 预览带 bbox:", A)
print("画后 笔迹   bbox:", B)
if A and B:
    print("左边缘差 %d, 右边缘差 %d, 上边缘差 %d, 下边缘差 %d"
          % (B[0] - A[0], B[2] - A[2], B[1] - A[1], B[3] - A[3]))



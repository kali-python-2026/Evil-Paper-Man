# -*- coding: utf-8 -*-
from PIL import Image
im = Image.open(r"D:\Evil Luce\import\scanf_save.png").convert("RGB")
CAN, BAR = (46, 48, 54), (38, 40, 46)

def extent(get, n, color):
    idx = [i for i in range(n) if get(i) == color]
    return (min(idx), max(idx)) if idx else None

cy = extent(lambda y: im.getpixel((1000, y)), 1080, CAN)
cx = extent(lambda x: im.getpixel((x, 600)), 1920, CAN)
by = extent(lambda y: im.getpixel((1000, y)), 1080, BAR)
print("画布 竖直: y %d..%d  高 %d" % (cy[0], cy[1], cy[1] - cy[0] + 1))
print("画布 水平: x %d..%d  宽 %d" % (cx[0], cx[1], cx[1] - cx[0] + 1))
print("顶栏 竖直: y %d..%d  高 %d" % (by[0], by[1], by[1] - by[0] + 1))
print("顶栏底 = 画布顶 ?", by[1] + 1 == cy[0] or by[1] + 2 == cy[0])

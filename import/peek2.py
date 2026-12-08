# -*- coding: utf-8 -*-
from PIL import Image
import glob, os, collections

# 1) 截图里放大三角的一条边，看编辑辅助描边在不在
s = Image.open(r"D:\Evil Luce\import\scanf_tri.png").convert("RGB")
s.crop((330, 180, 470, 260)).resize((560, 320), Image.NEAREST).save(r"D:\Evil Luce\import\zoom_edge.png")

# 2) 导出 png 里的颜色构成
f = sorted(glob.glob(r"D:\Evil Luce\x64\Release\OutPut\parts\part_*.png"))[-1]
im = Image.open(f).convert("RGBA")
cnt = collections.Counter(im.getdata())
print(os.path.basename(f), im.size, os.path.getsize(f), "B")
for c, n in cnt.most_common(6):
    print("   颜色", c, "像素", n)

# 3) 共边缝测试：把两个共享一条边的三角拼起来看有没有透明缝

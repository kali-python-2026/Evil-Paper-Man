# -*- coding: utf-8 -*-
"""共边缝测试：6 个三角拼成一个实心六边形（都从中心点出发），导出后逐像素查有没有透明缝"""
import subprocess, time, os, math, collections
from PIL import Image

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
PARTS = r"D:\Evil Luce\x64\Release\OutPut\parts"
OUT = r"D:\Evil Luce\import"

C = (500.0, 500.0); R = 300.0
ring = [(C[0] + R * math.cos(math.radians(a)), C[1] + R * math.sin(math.radians(a)))
        for a in range(0, 360, 60)]
lines = []
for i in range(6):
    a, b = ring[i], ring[(i + 1) % 6]
    lines.append("%d %d %d %d %d %d" % (C[0], C[1], round(a[0]), round(a[1]), round(b[0]), round(b[1])))

log = open(os.path.join(OUT, "scanf_seam.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdin=subprocess.PIPE)
time.sleep(3.5)
before = set(os.listdir(PARTS))
for ln in lines:
    p.stdin.write((ln + "\n").encode()); p.stdin.flush(); time.sleep(0.25)
time.sleep(0.5)
p.stdin.write(b"save\n"); p.stdin.flush()
time.sleep(1.2)
p.kill(); log.close()
print(open(os.path.join(OUT, "scanf_seam.log"), encoding="utf-8").read()[-500:])

new = [f for f in os.listdir(PARTS) if f not in before]
f = os.path.join(PARTS, sorted(new)[-1])
im = Image.open(f).convert("RGBA")
a = im.split()[3]
W, H = im.size
cnt = collections.Counter(im.getdata())
print(os.path.basename(f), "颜色种数", len(cnt), dict(cnt.most_common(3)))

# 六边形内部（严格内缩 1 像素）逐像素查 alpha
def inside(x, y):
    # 六边形：每个边所在的半平面
    for i in range(6):
        ax, ay = ring[i]; bx, by = ring[(i + 1) % 6]
        # 逆时针？用叉积判断点在同侧
        if (bx - ax) * (y - ay) - (by - ay) * (x - ax) > 0:
            return False
    return True

holes, inside_n, outside_n = 0, 0, 0
holes_at = []
for y in range(150, 851):
    for x in range(150, 851):
        px = a.getpixel((x, y))
        if inside(x + 0.5, y + 0.5):
            inside_n += 1
            if px == 0:
                holes += 1
                if len(holes_at) < 10: holes_at.append((x, y))
        else:
            if px > 0: outside_n += 1
print("六边形内部像素", inside_n, "其中透明(缝)", holes, holes_at)
print("外部多涂出来的像素", outside_n)

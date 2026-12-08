# -*- coding: utf-8 -*-
"""曲线连续性/针孔检查：画几条带急弯的曲线（粗细 20/60/8），
   然后沿贝塞尔的中心线逐点查 alpha，中心线必须全程不透明；再查整图有没有半透明灰边"""
import subprocess, time, os, math, collections
from PIL import Image

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
PARTS = os.path.join(CP, "OutPut", "parts")
OUT = r"D:\Evil Luce\import"

# (p0, c1, c2, p3, width)
CURVES = [
    ((150, 300), (150, 100), (450, 100), (450, 300), 20),    # 半圆弧，弯得厉害
    ((550, 220), (550, 900), (900, 900), (900, 220), 60),    # 大 U 形 + 粗带，两端曲率极高
    ((200, 620), (420, 700), (600, 560), (820, 640), 8),     # 平缓细带
    ((300, 850), (900, 850), (200, 780), (800, 780), 40),    # 自交 + 反向，最能暴露缝
]

def bez(p0, c1, c2, p3, t):
    mt = 1 - t
    x = mt**3*p0[0] + 3*mt*mt*t*c1[0] + 3*mt*t*t*c2[0] + t**3*p3[0]
    y = mt**3*p0[1] + 3*mt*mt*t*c1[1] + 3*mt*t*t*c2[1] + t**3*p3[1]
    return x, y

log = open(os.path.join(OUT, "scanf_curve3.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdin=subprocess.PIPE)
time.sleep(3.5)
before = set(os.listdir(PARTS))
def say(s, w=0.45):
    p.stdin.write((s + "\n").encode()); p.stdin.flush(); time.sleep(w)
say("curve")
for c in CURVES:
    say("width %d" % c[4], 0.2)
    say("%d %d %d %d %d %d %d %d" % (c[0]+c[1]+c[2]+c[3]))
time.sleep(0.3)
say("save", 1.2)
p.kill(); log.close()

new = [f for f in os.listdir(PARTS) if f not in before]
f = os.path.join(PARTS, sorted(new)[-1])
im = Image.open(f).convert("RGBA")
a = im.split()[3]
cnt = collections.Counter(im.getdata())
print(os.path.basename(f), "%dx%d" % im.size, os.path.getsize(f), "B  色数", len(cnt))
print("  色值:", [(c, n) for c, n in cnt.most_common(4)])

bad = 0
for ci, c in enumerate(CURVES):
    miss = []
    for i in range(1001):
        x, y = bez(c[0], c[1], c[2], c[3], i / 1000.0)
        xi, yi = int(round(x)), int(round(y))
        if 0 <= xi < 1000 and 0 <= yi < 1000 and a.getpixel((xi, yi)) == 0:
            miss.append((xi, yi))
    print("  曲线 %d（宽 %d）中心线 1001 点，透明点 %d 个 %s" % (ci + 1, c[4], len(miss), miss[:5]))
    bad += len(miss)

# 半透明像素 = 混色，说明有抗锯齿或者叠色
semi = sum(n for c, n in cnt.items() if c[3] not in (0, 255))
print("  半透明像素:", semi, " 中间色(非纯色):", len([c for c in cnt if c[3] == 255 and c != (226, 150, 60, 255)]))
print("结论:", "中心线全程连续，无针孔" if bad == 0 else "有 %d 个针孔" % bad)

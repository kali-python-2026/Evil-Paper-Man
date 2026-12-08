# -*- coding: utf-8 -*-
"""1px 直线的端头到底长什么样：导出 PNG 后把端点附近的像素打成字符图"""
import subprocess, time, os, glob
from PIL import Image

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
OUT = r"D:\Evil Luce\import"

log = open(os.path.join(OUT, "scanf_thin.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)


def send(cmd, wait=0.55):
    p.stdin.write((cmd + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(wait)


before = set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png")))
send("width 1")
send("color 255 60 60")
send("line")
send("500 300 700 300", 0.8)      # 横线，端点在 x=500 和 x=700
send("line")
send("300 200 300 400", 0.8)      # 竖线，端点在 y=200 和 y=400
send("save", 1.2)
send("quit", 0.4)
time.sleep(0.5)
p.kill(); log.close()

new = sorted(set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png"))) - before)
path = new[-1]
im = Image.open(path).convert("RGBA")
px = im.load()
W, H = im.size
print("导出", os.path.basename(path), im.size)


def dump(x0, x1, y0, y1, title):
    print("\n" + title)
    print("      " + "".join("%2d" % x for x in range(x0, x1 + 1)))
    for y in range(y0, y1 + 1):
        row = ""
        for x in range(x0, x1 + 1):
            r, g, b, a = px[x, y]
            row += " #" if a > 200 else (" +" if a > 0 else " .")
        print("%5d " % y + row)


dump(496, 505, 296, 304, "横线左端（端点 x=500, y=300）")
dump(695, 704, 296, 304, "横线右端（端点 x=700, y=300）")
dump(296, 304, 196, 204, "竖线上端（端点 x=300, y=200）")

# 统计这条横线一共占了多少像素、几行里有色
cols = {}
for y in range(0, H):
    for x in range(0, W):
        if px[x, y][3] > 0:
            cols.setdefault(y, []).append(x)
print("\n有颜色的行数:", len(cols))
for y in sorted(cols)[:8]:
    xs = cols[y]
    print("  y=%d  像素数 %d  x 范围 %d..%d" % (y, len(xs), min(xs), max(xs)))
print("总不透明像素:", sum(1 for y in range(H) for x in range(W) if px[x, y][3] > 200))
print("半透明像素:", sum(1 for y in range(H) for x in range(W) if 0 < px[x, y][3] <= 200))
print(open(os.path.join(OUT, "scanf_thin.log"), encoding="utf-8", errors="replace").read())

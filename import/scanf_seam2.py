# -*- coding: utf-8 -*-
"""接缝压力测试：4x4 网格、每格切两个三角（共 32 个），铺满 600x600 方块。
   导出后逐像素检查内部有没有透明缝。参数 nostroke 控制是否走同色描边。"""
import subprocess, time, os, sys, collections
from PIL import Image

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
PARTS = os.path.join(CP, "OutPut", "parts")
OUT = r"D:\Evil Luce\import"
NOSTROKE = "--nostroke" in sys.argv
X0, Y0, X1, Y1 = 200, 200, 800, 800
N = 4

env = dict(os.environ)
if NOSTROKE: env["SCANF_NOSTROKE"] = "1"
else:        env.pop("SCANF_NOSTROKE", None)

step = (X1 - X0) // N
lines = []
for gy in range(N):
    for gx in range(N):
        ax, ay = X0 + gx * step, Y0 + gy * step
        bx, by = ax + step, ay + step
        # 交替对角线方向，制造不同斜率的共边
        if (gx + gy) % 2 == 0:
            lines.append("%d %d %d %d %d %d" % (ax, ay, bx, ay, bx, by))
            lines.append("%d %d %d %d %d %d" % (ax, ay, bx, by, ax, by))
        else:
            lines.append("%d %d %d %d %d %d" % (ax, ay, bx, ay, ax, by))
            lines.append("%d %d %d %d %d %d" % (bx, ay, bx, by, ax, by))

log = open(os.path.join(OUT, "scanf_seam2.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdin=subprocess.PIPE, env=env)
time.sleep(3.5)
before = set(os.listdir(PARTS))
for ln in lines:
    p.stdin.write((ln + "\n").encode()); p.stdin.flush(); time.sleep(0.2)
time.sleep(0.4)
p.stdin.write(b"save\n"); p.stdin.flush()
time.sleep(1.3)
p.kill(); log.close()

new = [f for f in os.listdir(PARTS) if f not in before]
f = os.path.join(PARTS, sorted(new)[-1])
im = Image.open(f).convert("RGBA")
a = im.split()[3]
cnt = collections.Counter(im.getdata())
print("%s  描边=%s" % (os.path.basename(f), "关" if NOSTROKE else "开"))
print("  颜色种数 %d  %s" % (len(cnt), dict(cnt.most_common(3))))

holes = []; inner = 0
for y in range(Y0 + 2, Y1 - 1):
    for x in range(X0 + 2, X1 - 1):
        inner += 1
        if a.getpixel((x, y)) == 0:
            holes.append((x, y))
print("  内部像素 %d  透明(缝) %d  例: %s" % (inner, len(holes), holes[:6]))
print("  内部透明率 %.4f%%" % (100.0 * len(holes) / inner))

# -*- coding: utf-8 -*-
"""直线工具 + 更细线宽的验证：L 键切工具，width 1/2/3 画水平/垂直/45°，量实际像素厚度"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt, collections
from PIL import Image

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
PARTS = os.path.join(CP, "OutPut", "parts")
OUT = r"D:\Evil Luce\import"
u32 = ctypes.WinDLL("user32")
VK_L = 0x4C


def find_hwnd(pid):
    found = []
    @ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
    def cb(h, l):
        p = wt.DWORD(); u32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u32.IsWindowVisible(h): found.append(h)
        return True
    u32.EnumWindows(cb, 0)
    return found[0] if found else None


log = open(os.path.join(OUT, "scanf_line.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdin=subprocess.PIPE)
time.sleep(3.5)
h = find_hwnd(p.pid)
u32.SetForegroundWindow(h); time.sleep(0.4)

# 1) 键盘 L 切到直线
u32.keybd_event(VK_L, 0, 0, 0); time.sleep(0.05)
u32.keybd_event(VK_L, 0, 2, 0); time.sleep(0.4)

seq = [
    "1", "width 1", "line",
    "120 200 880 200",          # 水平，宽 1
    "4", "width 1", "120 260 120 800",   # 垂直，宽 1
    "2", "width 2", "120 900 880 900",   # 水平，宽 2
    "3", "width 3", "500 300 800 600",   # 45°，宽 3
    "5", "width 1", "200 400 700 900",   # 斜线，宽 1
]
before = set(os.listdir(PARTS))
for ln in seq:
    p.stdin.write((ln + "\n").encode()); p.stdin.flush(); time.sleep(0.22)
time.sleep(0.6)
p.stdin.write(b"save\n"); p.stdin.flush()
time.sleep(1.5)
p.kill(); log.close()

print("---- 日志 ----")
txt = open(os.path.join(OUT, "scanf_line.log"), encoding="utf-8").read()
print("\n".join([l for l in txt.splitlines() if ("工具" in l or "直线 #" in l or "粗细" in l or "保存" in l)]))

new = [f for f in os.listdir(PARTS) if f not in before]
f = os.path.join(PARTS, sorted(new)[-1])
im = Image.open(f).convert("RGBA")
print("导出", os.path.basename(f), im.size, os.path.getsize(f), "B")

px = im.load()
W, H = im.size


def col_hits(x, y0, y1):
    ys = [y for y in range(y0, y1) if px[x, y][3] > 0]
    return len(ys), (ys[0], ys[-1]) if ys else (None, None)


def row_hits(y, x0, x1):
    xs = [x for x in range(x0, x1) if px[x, y][3] > 0]
    return len(xs), (xs[0], xs[-1]) if xs else (None, None)


n, span = col_hits(500, 150, 250);  print("水平宽1  y=200 处竖切厚度 %d  像素范围 %s" % (n, span))
n, span = row_hits(600, 80, 160);   print("垂直宽1  x=120 处横切厚度 %d  像素范围 %s" % (n, span))
n, span = col_hits(500, 860, 940);  print("水平宽2  y=900 处竖切厚度 %d  像素范围 %s" % (n, span))
n, span = col_hits(650, 380, 520);  print("45°宽3   竖切厚度 %d（理论 3*sqrt2≈4.24） 范围 %s" % (n, span))

# 斜线宽 1 的像素量（长度 = hypot(500,500)=707，宽 1，理论 ≈707）
cnt = 0
for y in range(400, 900):
    for x in range(180, 730):
        if px[x, y][3] > 0:
            cnt += 1
print("斜线宽1  不透明像素 %d（理论 ≈707）" % cnt)

alphas = collections.Counter(im.split()[3].getdata())
cols = collections.Counter(im.getdata())
print("alpha 取值:", dict(alphas))
print("颜色:", {c: n for c, n in cols.items() if c[3] > 0})

# 裁一块放大看锯齿
im.crop((100, 180, 500, 300)).resize((1200, 360), Image.NEAREST).save(os.path.join(OUT, "line_thin_zoom.png"))
im.crop((460, 260, 860, 660)).resize((600, 600), Image.NEAREST).save(os.path.join(OUT, "line_45.png"))

bg = Image.new("RGBA", im.size, (60, 62, 68, 255))
bg.alpha_composite(im)
bg.convert("RGB").resize((520, 520)).save(os.path.join(OUT, "line_preview.png"))
print("预览完成")

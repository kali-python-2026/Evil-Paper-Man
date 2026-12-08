# -*- coding: utf-8 -*-
"""曲线功能实测
   阶段1：控制台敲两条曲线拼成一个闭合椭圆环（宽 20），再敲一条细曲线（宽 6），存图后逐像素核对
   阶段2：鼠标在曲线模式下点 3 个点，截图看控制多边形 / 控制柄 / 半透明预览
"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt, collections
from PIL import Image, ImageGrab

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
PARTS = os.path.join(CP, "OutPut", "parts")
OUT = r"D:\Evil Luce\import"
u32 = ctypes.WinDLL("user32")

def find_hwnd(pid):
    found = []
    @ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
    def cb(h, l):
        p = wt.DWORD(); u32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u32.IsWindowVisible(h): found.append(h)
        return True
    u32.EnumWindows(cb, 0)
    return found[0] if found else None

def click(x, y):
    u32.SetCursorPos(x, y); time.sleep(0.18)
    u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.05)
    u32.mouse_event(0x0004, 0, 0, 0, 0); time.sleep(0.28)

# ---------- 阶段 1 ----------
log = open(os.path.join(OUT, "scanf_curve.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdin=subprocess.PIPE)
time.sleep(3.5)
before = set(os.listdir(PARTS))

def say(line, wait=0.45):
    p.stdin.write((line + "\n").encode()); p.stdin.flush(); time.sleep(wait)

say("curve")
say("width 20")
say("300 400 300 200 700 200 700 400")      # 上半弧：向左上、向右上鼓
say("700 400 700 600 300 600 300 400")      # 下半弧：接在 (700,400)，收在起点 (300,400)
say("width 6")
say("250 750 450 620 650 880 850 750")      # 一条 S 形细带
time.sleep(0.4)
say("save", 1.2)
p.kill(); log.close()

txt = open(os.path.join(OUT, "scanf_curve.log"), encoding="utf-8").read()
print("\n".join([l for l in txt.splitlines() if "曲线 #" in l or "保存" in l or "工具" in l or "粗细" in l]))

new = [f for f in os.listdir(PARTS) if f not in before]
f = os.path.join(PARTS, sorted(new)[-1])
im = Image.open(f).convert("RGBA")
a = im.split()[3]
cnt = collections.Counter(im.getdata())
print("%s %dx%d %d B 色数 %d" % (os.path.basename(f), im.width, im.height, os.path.getsize(f), len(cnt)))
print("  不透明像素", sum(1 for v in cnt.elements() if False) or sum(n for c, n in cnt.items() if c[3] > 0),
      " bbox", a.getbbox())

# 椭圆环的两个接缝点必须被填实（曲线端点相接处不能断）
for pt in ((300, 400), (700, 400)):
    print("  端点 %s alpha=%d" % (pt, a.getpixel(pt)))

# y=400 这一行穿过环的左右两侧，量两段带宽，应各约 20 像素
row = [a.getpixel((x, 400)) for x in range(200, 820)]
runs, s = [], None
for i, v in enumerate(row):
    if v > 0 and s is None: s = i
    if v == 0 and s is not None: runs.append((200 + s, i - s)); s = None
print("  y=400 处不透明段 (起点x, 宽):", runs)

# ---------- 阶段 2 ----------
log2 = open(os.path.join(OUT, "scanf_curve2.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log2, stdin=subprocess.PIPE)
time.sleep(3.5)
h = find_hwnd(p.pid)
r = wt.RECT(); u32.GetClientRect(h, ctypes.byref(r))
pt = wt.POINT(0, 0); u32.ClientToScreen(h, ctypes.byref(pt))
ox, oy, cw, ch = pt.x, pt.y, r.right, r.bottom

def say2(line, wait=0.45):
    p.stdin.write((line + "\n").encode()); p.stdin.flush(); time.sleep(wait)

say2("curve")
say2("width 28")
say2("2")
for dx, dy in ((0.25, 0.30), (0.30, 0.12), (0.62, 0.15), (0.68, 0.42)):
    click(ox + int(cw * dx), oy + int(ch * dy))
say2("width 12")
say2("3")
say2("300 700 420 560 640 860 780 700")     # 已落一条曲线，能看到成品
time.sleep(0.3)
# 再点 3 个点，留一个待定，鼠标停在第四点位置看预览
for dx, dy in ((0.18, 0.60), (0.22, 0.80), (0.45, 0.86)):
    click(ox + int(cw * dx), oy + int(ch * dy))
u32.SetCursorPos(ox + int(cw * 0.62), oy + int(ch * 0.72))
time.sleep(0.6)
r2 = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(r2))
ImageGrab.grab(bbox=(r2.left, r2.top, r2.right, r2.bottom)).save(os.path.join(OUT, "scanf_curve.png"))
p.kill(); log2.close()
print("截图:", os.path.join(OUT, "scanf_curve.png"))

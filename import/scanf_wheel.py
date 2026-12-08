# -*- coding: utf-8 -*-
"""SAI 式取色器验证：色环点选、内方块点选、拖拽续取、导出像素核对"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt, collections, math
from PIL import Image, ImageGrab

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
PARTS = os.path.join(CP, "OutPut", "parts")
OUT = r"D:\Evil Luce\import"
TOPBAR = 60
u32 = ctypes.WinDLL("user32")
LDOWN, LUP = 0x0002, 0x0004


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
    u32.SetCursorPos(x, y); time.sleep(0.2)
    u32.mouse_event(LDOWN, 0, 0, 0, 0); time.sleep(0.06)
    u32.mouse_event(LUP, 0, 0, 0, 0); time.sleep(0.3)


def drag(pts, step=0.03):
    u32.SetCursorPos(pts[0][0], pts[0][1]); time.sleep(0.2)
    u32.mouse_event(LDOWN, 0, 0, 0, 0); time.sleep(0.1)
    for x, y in pts[1:]:
        u32.SetCursorPos(x, y); time.sleep(step)
    time.sleep(0.1)
    u32.mouse_event(LUP, 0, 0, 0, 0); time.sleep(0.3)


log = open(os.path.join(OUT, "scanf_wheel.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdin=subprocess.PIPE)
time.sleep(3.5)
h = find_hwnd(p.pid)
cr = wt.RECT(); u32.GetClientRect(h, ctypes.byref(cr))
pt = wt.POINT(0, 0); u32.ClientToScreen(h, ctypes.byref(pt))
cw, chh = cr.right, cr.bottom
wr = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(wr))
print("客户区 %dx%d 原点 (%d,%d)" % (cw, chh, pt.x, pt.y))

def shot(name):
    f = os.path.join(OUT, name)
    ImageGrab.grab(bbox=(wr.left, wr.top, wr.right, wr.bottom)).save(f)
    print("截图", name)

# 面板几何（与 Scanf.cpp 里的常量对齐）
WHEEL, WGAP, PPAD, HDR = 156.0, 10.0, 12.0, 26.0
PW = 224.0
PH = PPAD * 2 + HDR + WHEEL + WGAP + 6 * 30 + 5 * 4
BX = cw - PW - 16
BY = TOPBAR + 12
CX = BX + PW * 0.5
CY = BY + PPAD + HDR + WHEEL * 0.5
R1 = WHEEL * 0.5
R0 = R1 - 20
HS = R0 * 1.34
SX, SY = CX - HS * 0.5, CY - HS * 0.5
RM = (R0 + R1) * 0.5
print("面板 %.0fx%.0f @(%.0f,%.0f)  环心(%.0f,%.0f) R %.0f~%.0f  方块 (%.0f,%.0f) %.1f" %
      (PW, PH, BX, BY, CX, CY, R0, R1, SX, SY, HS))

def S(x, y):
    return pt.x + int(round(x)), pt.y + int(round(y))

click(pt.x + 160, pt.y + 29)      # 开色板
shot("wheel_on.png")

# 1) 色环：正右 = hue 0°（红）
click(*S(CX + RM, CY))
shot("wheel_ring_red.png")

# 2) 色环：120° = 绿、240° = 蓝
click(*S(CX + RM * math.cos(math.radians(120)), CY + RM * math.sin(math.radians(120))))
shot("wheel_ring_green.png")
click(*S(CX + RM * math.cos(math.radians(240)), CY + RM * math.sin(math.radians(240))))
shot("wheel_ring_blue.png")

# 3) 内方块左上角 = 近白（S 小 V 大）
click(*S(SX + 3, SY + 3))
shot("wheel_sq_white.png")

# 4) 内方块正中 = 半饱和半亮
click(*S(SX + HS * 0.5, SY + HS * 0.5))
shot("wheel_sq_mid.png")

# 5) 色环上按住拖一圈（续取）
ring = [S(CX + RM * math.cos(math.radians(a)), CY + RM * math.sin(math.radians(a)))
        for a in range(300, 421, 5)]
drag(ring)
shot("wheel_drag.png")

# 6) 拖完这一色画三角并导出，核对像素
for ln in ["tri", "300 300 500 300 400 450"]:
    p.stdin.write((ln + "\n").encode()); p.stdin.flush(); time.sleep(0.25)
before = set(os.listdir(PARTS))
p.stdin.write(b"save\n"); p.stdin.flush(); time.sleep(1.4)
shot("wheel_final.png")
p.kill(); log.close()

txt = open(os.path.join(OUT, "scanf_wheel.log"), encoding="utf-8").read()
print("---- 日志 ----")
print("\n".join([l for l in txt.splitlines() if ("取色" in l or "选色" in l or "三角 #" in l or "保存" in l)]))

new = [f for f in os.listdir(PARTS) if f not in before]
if new:
    f = os.path.join(PARTS, sorted(new)[-1])
    im = Image.open(f).convert("RGBA")
    cnt = collections.Counter(list(im.getdata()))
    print("导出", os.path.basename(f), im.size)
    print("颜色:", {c: n for c, n in cnt.items() if c[3] > 0})
else:
    print("!! 没有新导出图")

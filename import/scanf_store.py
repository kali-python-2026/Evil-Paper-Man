# -*- coding: utf-8 -*-
"""双击存色验证：取一个自由色 → 双击某槽 → 槽变色、日志出现存色、导出像素就是它"""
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


def click(x, y, hold=0.05, after=0.3):
    u32.SetCursorPos(x, y); time.sleep(0.18)
    u32.mouse_event(LDOWN, 0, 0, 0, 0); time.sleep(hold)
    u32.mouse_event(LUP, 0, 0, 0, 0); time.sleep(after)


def dblclick(x, y):
    u32.SetCursorPos(x, y); time.sleep(0.18)
    u32.mouse_event(LDOWN, 0, 0, 0, 0); time.sleep(0.05)
    u32.mouse_event(LUP, 0, 0, 0, 0); time.sleep(0.10)
    u32.mouse_event(LDOWN, 0, 0, 0, 0); time.sleep(0.05)
    u32.mouse_event(LUP, 0, 0, 0, 0); time.sleep(0.35)


log = open(os.path.join(OUT, "scanf_store.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdin=subprocess.PIPE)
time.sleep(3.5)
h = find_hwnd(p.pid)
cr = wt.RECT(); u32.GetClientRect(h, ctypes.byref(cr))
pt = wt.POINT(0, 0); u32.ClientToScreen(h, ctypes.byref(pt))
cw, chh = cr.right, cr.bottom
wr = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(wr))
print("客户区 %dx%d 原点 (%d,%d)" % (cw, chh, pt.x, pt.y))

def shot(name, box=None):
    f = os.path.join(OUT, name)
    ImageGrab.grab(bbox=(wr.left, wr.top, wr.right, wr.bottom)).save(f)
    if box:
        im = Image.open(f).crop(box)
        im = im.resize((im.width * 2, im.height * 2), Image.NEAREST)
        im.save(f.replace(".png", "_zoom.png"))
    print("截图", name)

WHEEL, WGAP, PPAD, HDR = 156.0, 10.0, 12.0, 26.0
PW = 224.0
BX = cw - PW - 16
BY = TOPBAR + 12
CX = BX + PW * 0.5
CY = BY + PPAD + HDR + WHEEL * 0.5
R1 = WHEEL * 0.5
R0 = R1 - 20
HS = R0 * 1.34
SX, SY = CX - HS * 0.5, CY - HS * 0.5
RM = (R0 + R1) * 0.5
GRID_Y0 = BY + PPAD + HDR + WHEEL + WGAP

def S(x, y):
    return pt.x + int(round(x)), pt.y + int(round(y))

def cell(i):
    c, r = i % 6, i // 6
    return S(BX + PPAD + c * 34 + 15, GRID_Y0 + r * 34 + 15)

click(pt.x + 160, pt.y + 29)                       # 开色板
shot("store_before.png", (1140, 90, 1380, 500))

# 1) 取一个不常见的自由色：色环 300°（品红），方块 (0.8, 0.35) 位置
click(*S(CX + RM * math.cos(math.radians(-300)), CY + RM * math.sin(math.radians(-300))))
click(*S(SX + HS * 0.8, SY + HS * 0.65))
shot("store_picked.png", (1140, 90, 1380, 500))

# 2) 双击第 20 格（索引 19）把它存进去
dblclick(*cell(19))
shot("store_after.png", (1140, 90, 1380, 500))

# 3) 顺手用这个刚存的槽画三角并导出，看导出色是否就是它
for ln in ["tri", "200 200 400 200 300 350"]:
    p.stdin.write((ln + "\n").encode()); p.stdin.flush(); time.sleep(0.25)
before = set(os.listdir(PARTS))
p.stdin.write(b"save\n"); p.stdin.flush(); time.sleep(1.4)

# 4) 再单击另一个槽（不双击），确认不会误存
click(*cell(0))
click(*cell(19))
shot("store_single.png", (1140, 90, 1380, 500))
p.kill(); log.close()

txt = open(os.path.join(OUT, "scanf_store.log"), encoding="utf-8").read()
print("---- 日志 ----")
print("\n".join([l for l in txt.splitlines() if ("取色" in l or "选色" in l or "存色" in l or "三角 #" in l or "保存" in l)]))

new = [f for f in os.listdir(PARTS) if f not in before]
f = os.path.join(PARTS, sorted(new)[-1])
im = Image.open(f).convert("RGBA")
cnt = collections.Counter(list(im.getdata()))
print("导出", os.path.basename(f), im.size)
print("颜色:", {c: n for c, n in cnt.items() if c[3] > 0})

# 5) 直接从截图里读第 20 格中心的像素，确认格子真的变色了
im2 = Image.open(os.path.join(OUT, "store_after.png")).convert("RGB")
gx = BX + PPAD + 1 * 34 + 15
gy = GRID_Y0 + 3 * 34 + 15
print("槽 20 屏上像素:", im2.getpixel((int(gx), int(gy))))

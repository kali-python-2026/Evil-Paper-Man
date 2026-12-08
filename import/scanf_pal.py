# -*- coding: utf-8 -*-
"""36 色色板验证：点按钮开板、点格子选色、点板内空白不落点、导出颜色是否真是那一格"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt, collections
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
    u32.SetCursorPos(x, y); time.sleep(0.25)
    u32.mouse_event(LDOWN, 0, 0, 0, 0); time.sleep(0.06)
    u32.mouse_event(LUP, 0, 0, 0, 0); time.sleep(0.35)


log = open(os.path.join(OUT, "scanf_pal.log"), "w", encoding="utf-8")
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
    return f

shot("pal_off.png")

# 1) 点「色板」按钮（保存按钮右边）
click(pt.x + 160, pt.y + 29)
shot("pal_on.png")

# 2) 弹板格位：palBox.x = ww-224-16, y = TOPBAR+12；格 30 间距 34，起点 +12/+26
PX = cw - 224 - 16 + 12
PY = TOPBAR + 12 + 12 + 26
def cell(c, r):
    return pt.x + PX + c * 34 + 15, pt.y + PY + r * 34 + 15

click(*cell(2, 1))     # 索引 8 = 第 9 格「米肤」
shot("pal_pick.png")

# 3) 点板内空白（格子下方留白）
click(pt.x + cw - 240 + 8, pt.y + TOPBAR + 12 + 240)

# 4) 画个三角并用这格颜色导出
for ln in ["tri", "600 300 700 300 650 400"]:
    p.stdin.write((ln + "\n").encode()); p.stdin.flush(); time.sleep(0.25)
time.sleep(0.4)
before = set(os.listdir(PARTS))
p.stdin.write(b"save\n"); p.stdin.flush()
time.sleep(1.4)
click(*cell(0, 5))     # 再选一格看看选中环跟着走
shot("pal_sel.png")
p.kill(); log.close()

txt = open(os.path.join(OUT, "scanf_pal.log"), encoding="utf-8").read()
print("---- 日志 ----")
print("\n".join([l for l in txt.splitlines() if ("色板" in l or "选色" in l or "待定" in l or "三角 #" in l or "保存" in l)]))

new = [f for f in os.listdir(PARTS) if f not in before]
f = os.path.join(PARTS, sorted(new)[-1])
im = Image.open(f).convert("RGBA")
cnt = collections.Counter(im.get_flattened_data() if hasattr(im, "get_flattened_data") else im.getdata())
print("导出", os.path.basename(f), im.size)
print("颜色:", {c: n for c, n in cnt.items() if c[3] > 0})

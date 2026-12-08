# -*- coding: utf-8 -*-
"""验证顶栏色板点击：点第 5 个色块，再用鼠标画一个三角，日志里颜色应为 #6EAA78"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt
from PIL import ImageGrab

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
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
    u32.SetCursorPos(x, y); time.sleep(0.2)
    u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.05)
    u32.mouse_event(0x0004, 0, 0, 0, 0); time.sleep(0.3)

log = open(os.path.join(OUT, "scanf_swatch.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log)
time.sleep(4)
h = find_hwnd(p.pid)
r = wt.RECT(); u32.GetClientRect(h, ctypes.byref(r))
pt = wt.POINT(0, 0); u32.ClientToScreen(h, ctypes.byref(pt))
ox, oy, cw, ch = pt.x, pt.y, r.right, r.bottom
print("客户区宽 %d" % cw)

# 色板：右侧 16 内边距，8 个 24px 方块、间隔 6
x0 = cw - 16 - (8 * 24 + 7 * 6)
for i in (4, 2):
    click(ox + x0 + i * 30 + 12, oy + 30)
# 用选中的颜色画一个三角
for dx, dy in ((0.30, 0.25), (0.55, 0.30), (0.40, 0.55)):
    click(ox + int(cw * dx), oy + int(ch * dy))
time.sleep(0.5)
ImageGrab.grab().save(os.path.join(OUT, "scanf_swatch.png"))
p.kill(); log.close()
print(open(os.path.join(OUT, "scanf_swatch.log"), encoding="utf-8").read().strip())

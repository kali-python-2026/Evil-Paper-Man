# -*- coding: utf-8 -*-
"""界面实拍：直线工具 + 已经定了一个起点时的半透明预览"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt
from PIL import Image, ImageGrab

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
OUT = r"D:\Evil Luce\import"
TOPBAR = 60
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


log = open(os.path.join(OUT, "scanf_lineui.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdin=subprocess.PIPE)
time.sleep(3.5)
h = find_hwnd(p.pid)

cr = wt.RECT(); u32.GetClientRect(h, ctypes.byref(cr))
pt = wt.POINT(0, 0); u32.ClientToScreen(h, ctypes.byref(pt))
cw, chh = cr.right, cr.bottom
wr = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(wr))

seq = [
    "line", "width 18", "3",
    "300 250 700 250",              # 横梁
    "300 250 300 750",              # 立柱
    "700 250 700 750",
    "300 750 700 750",
    "width 6", "5",
    "330 300 670 700",              # 斜撑
    "670 300 330 700",
]
for ln in seq:
    p.stdin.write((ln + "\n").encode()); p.stdin.flush(); time.sleep(0.2)
time.sleep(0.5)

scale0 = min(cw / 1000.0, (chh - TOPBAR) / 1000.0)
ox = (cw - 1000 * scale0) / 2.0
oy = TOPBAR + ((chh - TOPBAR) - 1000 * scale0) / 2.0


def to_screen(x, y):
    return int(pt.x + ox + x * scale0), int(pt.y + oy + y * scale0)


# 起点定在 (250,180)，鼠标移到 (760,860)，预览应该是一条半透明斜带
sx, sy = to_screen(250, 180)
u32.SetCursorPos(sx, sy); time.sleep(0.3)
u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.05)   # LEFTDOWN
u32.mouse_event(0x0004, 0, 0, 0, 0); time.sleep(0.4)    # LEFTUP

mx, my = to_screen(760, 860)
u32.SetCursorPos(mx, my); time.sleep(0.7)

ImageGrab.grab(bbox=(wr.left, wr.top, wr.right, wr.bottom)).save(os.path.join(OUT, "line_ui.png"))
p.kill(); log.close()

txt = open(os.path.join(OUT, "scanf_lineui.log"), encoding="utf-8").read()
print("\n".join([l for l in txt.splitlines() if ("直线 #" in l or "待定" in l or "工具" in l)][-6:]))
print("截图 line_ui.png")

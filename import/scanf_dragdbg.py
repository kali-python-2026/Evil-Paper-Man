# -*- coding: utf-8 -*-
"""排查：为什么 move 模式下左键点击没进事件处理"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
OUT = r"D:\Evil Luce\import"
u32 = ctypes.WinDLL("user32")
WIN_W, WIN_H, TOP = 1382, 928, 60
SCALE = min(WIN_W / 1000.0, (WIN_H - TOP) / 1000.0)
OX = (WIN_W - 1000.0 * SCALE) * 0.5
OY = TOP + ((WIN_H - TOP) - 1000.0 * SCALE) * 0.5


def find_hwnd(pid):
    found = []
    @ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
    def cb(h, l):
        p = wt.DWORD(); u32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u32.IsWindowVisible(h): found.append(h)
        return True
    u32.EnumWindows(cb, 0)
    return found[0] if found else None


logpath = os.path.join(OUT, "scanf_dragdbg.log")
log = open(logpath, "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid)
cr = wt.RECT(); u32.GetClientRect(h, ctypes.byref(cr))
pt = wt.POINT(0, 0); u32.ClientToScreen(h, ctypes.byref(pt))


def send(cmd, wait=0.6):
    p.stdin.write((cmd + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(wait)


def click(cx, cy, tag):
    sx = int(pt.x + OX + cx * SCALE); sy = int(pt.y + OY + cy * SCALE)
    u32.SetForegroundWindow(h); time.sleep(0.15)
    print(tag, "fg=", u32.GetForegroundWindow() == h, "screen", sx, sy)
    u32.SetCursorPos(sx, sy); time.sleep(0.2)
    u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.1)
    u32.mouse_event(0x0004, 0, 0, 0, 0); time.sleep(0.4)


send("width 12")
send("rect 300 300 700 700")
send("color 90 200 130")
send("fill 500 500", 1.0)
send("move", 0.5)
click(500, 500, "第一次点击(移动模式)")
send("undo", 0.3)
send("move", 0.3)
click(500, 500, "第二次点击")
p.kill(); log.close()
print(open(logpath, encoding="utf-8", errors="replace").read())

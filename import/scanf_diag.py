# -*- coding: utf-8 -*-
"""量窗口位置 / DPI / 光标落点，查为什么 SetCursorPos 落到了客户区左上角"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP = r"D:\Evil Luce\x64\Release"
u32 = ctypes.WinDLL("user32")
shcore = ctypes.WinDLL("shcore")


def find_hwnd(pid):
    found = []

    @ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
    def cb(h, l):
        p = wt.DWORD(); u32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u32.IsWindowVisible(h): found.append(h)
        return True
    u32.EnumWindows(cb, 0)
    return found[0] if found else None


u32.SetProcessDPIAware()
try:
    shcore.SetProcessDpiAwareness(2)
except Exception:
    pass

p = subprocess.Popen([EXE], cwd=CP, stderr=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid)
wr = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(wr))
cr = wt.RECT(); u32.GetClientRect(h, ctypes.byref(cr))
pt = wt.POINT(0, 0); u32.ClientToScreen(h, ctypes.byref(pt))
print("GetWindowRect", wr.left, wr.top, wr.right, wr.bottom)
print("GetClientRect", cr.left, cr.top, cr.right, cr.bottom)
print("ClientToScreen", pt.x, pt.y)

cur = wt.POINT(0, 0); u32.GetCursorPos(ctypes.byref(cur))
print("光标前", cur.x, cur.y)
u32.SetForegroundWindow(h); time.sleep(0.3)
u32.SetCursorPos(pt.x + 700, pt.y + 400); time.sleep(0.3)
u32.GetCursorPos(ctypes.byref(cur))
print("光标后", cur.x, cur.y, " 期望", pt.x + 700, pt.y + 400)
print("screen", u32.GetSystemMetrics(0), u32.GetSystemMetrics(1))
print("dpi", u32.GetDpiForWindow(h) if hasattr(u32, "GetDpiForWindow") else "?")
p.stdin.write(b"quit\n"); p.stdin.flush(); time.sleep(0.5); p.kill()

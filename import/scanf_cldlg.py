# -*- coding: utf-8 -*-
"""只测原生框：改成往 Edit 子控件塞路径 + 回车"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt
from PIL import Image, ImageDraw

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP = r"D:\Evil Luce\x64\Release"
OUT = r"D:\Evil Luce\import"
u32 = ctypes.WinDLL("user32")
IMG = os.path.join(OUT, "cv_test2.png")
cv = Image.new("RGBA", (600, 400), (0, 0, 0, 0))
d = ImageDraw.Draw(cv)
d.rectangle([50, 50, 550, 350], fill=(30, 180, 90, 255))
cv.save(IMG)


def find_hwnd(pid, cls, minw=0):
    found = []

    @ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
    def cb(h, l):
        p = wt.DWORD(); u32.GetWindowThreadProcessId(h, ctypes.byref(p))
        b = ctypes.create_unicode_buffer(64); u32.GetClassNameW(h, b, 64)
        if p.value == pid and b.value == cls and u32.IsWindowVisible(h):
            r = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(r))
            if (r.right - r.left) >= minw: found.append(h)
        return True
    u32.EnumWindows(cb, 0)
    return found


def children(hw):
    out = []

    @ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
    def cb(h, l):
        b = ctypes.create_unicode_buffer(64); u32.GetClassNameW(h, b, 64)
        t = ctypes.create_unicode_buffer(64); u32.GetWindowTextW(h, t, 64)
        rid = u32.GetDlgCtrlID(h)
        out.append((h, b.value, t.value, rid))
        return True
    u32.EnumChildWindows(hw, cb, 0)
    return out


def click(x, y):
    u32.SetCursorPos(x, y); time.sleep(0.15)
    u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.08)
    u32.mouse_event(0x0004, 0, 0, 0, 0); time.sleep(0.1)


logp = os.path.join(OUT, "scanf_cldlg.log")
log = open(logp, "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid, "SDL_app", 1200)[0]
wr = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(wr))
cx, cy = wr.left + 8, wr.top + 39
click(cx + 700, wr.top + 12); time.sleep(0.4)
click(cx + 217, cy + 29); time.sleep(2.5)

dlg = find_hwnd(p.pid, "#32770")[0]
kids = children(dlg)
edits = [k for k in kids if k[1] == "Edit"]
print("Edit 子控件:", [(k[3], k[1], k[2]) for k in edits])
target = None
for k in edits:
    if k[3] == 1148: target = k[0]
if target is None and edits: target = edits[0][0]
print("目标 edit:", hex(target) if target else None)
if target:
    u32.SendMessageW(target, 0x000C, 0, IMG)     # WM_SETTEXT
    time.sleep(0.4)
    u32.SetForegroundWindow(dlg); time.sleep(0.3)
    u32.SetFocus(target); time.sleep(0.2)
    u32.keybd_event(0x0D, 0, 0, 0); time.sleep(0.06)
    u32.keybd_event(0x0D, 0, 2, 0)
    time.sleep(2.5)
print("对话框还在:", bool(find_hwnd(p.pid, "#32770")))
time.sleep(1.0)
p.stdin.write(b"save\n"); p.stdin.flush(); time.sleep(1.5)
p.stdin.write(b"quit\n"); p.stdin.flush(); time.sleep(0.5)
p.kill(); log.close()
print("---- log ----")
print(open(logp, encoding="utf-8", errors="replace").read()[-800:])

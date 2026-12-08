# -*- coding: utf-8 -*-
"""参考图可视验证（强制置顶）：42% / 100% / 12% + 卸下，并量画布均色"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt
from PIL import Image, ImageGrab

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
OUT = r"D:\Evil Luce\import"
REF = os.path.join(OUT, "ref_test.png")
u32 = ctypes.WinDLL("user32")
HWND_TOPMOST, HWND_NOTOPMOST = -1, -2
SWP_NOMOVE, SWP_NOSIZE, SWP_SHOWWINDOW = 0x0002, 0x0001, 0x0040


def find_hwnd(pid):
    found = []
    @ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
    def cb(h, l):
        p = wt.DWORD(); u32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u32.IsWindowVisible(h): found.append(h)
        return True
    u32.EnumWindows(cb, 0)
    return found[0] if found else None


log = open(os.path.join(OUT, "scanf_ref3.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid)
u32.SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW)
time.sleep(0.6)
cr = wt.RECT(); u32.GetClientRect(h, ctypes.byref(cr))
pt = wt.POINT(0, 0); u32.ClientToScreen(h, ctypes.byref(pt))
print("客户区 %dx%d  客户区左上屏幕坐标 (%d,%d)" % (cr.right, cr.bottom, pt.x, pt.y))

def shot(name):
    time.sleep(0.5)
    wr = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(wr))
    f = os.path.join(OUT, name)
    ImageGrab.grab(bbox=(wr.left, wr.top, wr.right, wr.bottom)).save(f)
    print("截图", name)
    return f, (pt.x - wr.left, pt.y - wr.top)

def send(cmd, wait=0.8):
    p.stdin.write((cmd + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(wait)

shot("ref3_none.png")
send('open %s' % REF, 1.2)
shot("ref3_42.png")
send("refalpha 100", 0.7)
shot("ref3_100.png")
send("refalpha 12", 0.7)
shot("ref3_12.png")
send("unref", 0.7)
shot("ref3_off.png")
p.kill(); log.close()

def avg(name):
    im = Image.open(os.path.join(OUT, name)).convert("RGB")
    ox, oy = pt.x - 8, pt.y - 31
    # 画布 866x866 居中在客户区（客户区高 928，顶栏 60）
    x0 = ox + (cr.right - 866) // 2 + 100
    y0 = oy + 60 + (cr.bottom - 60 - 866) // 2 + 100
    patch = im.crop((x0, y0, x0 + 666, y0 + 666))
    px = list(patch.getdata())
    return tuple(sum(c[i] for c in px) // len(px) for i in range(3))

for nm in ["ref3_none.png", "ref3_42.png", "ref3_100.png", "ref3_12.png", "ref3_off.png"]:
    print("%-14s 画布均色 %s" % (nm, avg(nm)))

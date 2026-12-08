# -*- coding: utf-8 -*-
"""三角块也能拖：画个三角形，移动模式下拖 100px，导出核对旧位置透明、新位置是三角色"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt, glob
from PIL import Image

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
OUT = r"D:\Evil Luce\import"
u32 = ctypes.WinDLL("user32")
g32 = ctypes.WinDLL("gdi32")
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


def grab(hwnd, path):
    wr = wt.RECT(); u32.GetWindowRect(hwnd, ctypes.byref(wr))
    w, hgt = wr.right - wr.left, wr.bottom - wr.top
    hdc = u32.GetWindowDC(hwnd); mdc = g32.CreateCompatibleDC(hdc)
    bmp = g32.CreateCompatibleBitmap(hdc, w, hgt); g32.SelectObject(mdc, bmp)
    u32.PrintWindow(hwnd, mdc, 2)

    class BIH(ctypes.Structure):
        _fields_ = [("biSize", wt.DWORD), ("biWidth", wt.LONG), ("biHeight", wt.LONG),
                    ("biPlanes", wt.WORD), ("biBitCount", wt.WORD), ("biCompression", wt.DWORD),
                    ("biSizeImage", wt.DWORD), ("biXPelsPerMeter", wt.LONG), ("biYPelsPerMeter", wt.LONG),
                    ("biClrUsed", wt.DWORD), ("biClrImportant", wt.DWORD)]
    bi = BIH(); bi.biSize = ctypes.sizeof(BIH); bi.biWidth = w; bi.biHeight = -hgt
    bi.biPlanes = 1; bi.biBitCount = 32; bi.biCompression = 0
    buf = ctypes.create_string_buffer(w * hgt * 4)
    g32.GetDIBits(mdc, bmp, 0, hgt, buf, ctypes.byref(bi), 0)
    Image.frombuffer("RGBA", (w, hgt), buf, "raw", "BGRA", 0, 1).convert("RGB").save(os.path.join(OUT, path))
    g32.DeleteObject(bmp); g32.DeleteDC(mdc); u32.ReleaseDC(hwnd, hdc)


log = open(os.path.join(OUT, "scanf_move2.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid)
pt = wt.POINT(0, 0); u32.ClientToScreen(h, ctypes.byref(pt))


def send(cmd, wait=0.6):
    p.stdin.write((cmd + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(wait)


def screen_of(cx, cy):
    return int(pt.x + OX + cx * SCALE), int(pt.y + OY + cy * SCALE)


before = set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png")))

send("color 230 90 140")
send("tri")
send("150 700 330 700 240 850", 0.9)
send("move", 0.4)
sx, sy = screen_of(240, 760)
ex, ey = screen_of(340, 760)
u32.SetForegroundWindow(h); time.sleep(0.25)
u32.SetCursorPos(sx, sy); time.sleep(0.2)
u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.1)
for i in range(1, 16):
    u32.SetCursorPos(sx + (ex - sx) * i // 15, sy)
    time.sleep(0.03)
time.sleep(0.15)
grab(h, "move2_dragging.png")
u32.mouse_event(0x0004, 0, 0, 0, 0)
time.sleep(0.4)
grab(h, "move2_done.png")
send("save", 1.2)
send("quit", 0.3)
time.sleep(0.5)
p.kill(); log.close()

new = sorted(set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png"))) - before)
print("新导出:", new)
if new:
    im = Image.open(new[-1]).convert("RGBA")
    for name, xy in [("旧位置(240,740)", (240, 740)), ("新位置(340,740)", (340, 740)),
                     ("三角尖新(340,848)", (340, 848))]:
        print("  ", name, im.getpixel(xy))
print(open(os.path.join(OUT, "scanf_move2.log"), encoding="utf-8", errors="replace").read())

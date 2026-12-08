# -*- coding: utf-8 -*-
"""矩形工具 + 色块拖动：console 造矩形和填充，再用真鼠标把色块拖走，截图 + 导出像素核对"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt, glob
from PIL import Image

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
OUT = r"D:\Evil Luce\import"
u32 = ctypes.WinDLL("user32")
g32 = ctypes.WinDLL("gdi32")

WIN_W, WIN_H, TOP = 1382, 928, 60          # 应用自己 log 的窗口/客户区尺寸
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
    img = Image.frombuffer("RGBA", (w, hgt), buf, "raw", "BGRA", 0, 1).convert("RGB")
    img.save(os.path.join(OUT, path))
    g32.DeleteObject(bmp); g32.DeleteDC(mdc); u32.ReleaseDC(hwnd, hdc)
    return img


log = open(os.path.join(OUT, "scanf_rect_move.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid)
u32.SetWindowPos(h, -1, 0, 0, 0, 0, 0x0001 | 0x0002)   # HWND_TOPMOST, 不改尺寸
u32.SetForegroundWindow(h)
time.sleep(0.4)

cr = wt.RECT(); u32.GetClientRect(h, ctypes.byref(cr))
pt = wt.POINT(0, 0); u32.ClientToScreen(h, ctypes.byref(pt))
print("客户区", cr.right, cr.bottom, "原点", pt.x, pt.y)


def screen_of(cx, cy):
    return int(pt.x + OX + cx * SCALE), int(pt.y + OY + cy * SCALE)


def send(cmd, wait=0.6):
    p.stdin.write((cmd + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(wait)


before = set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png")))

send("width 12")
send("color 32 34 40")
send("rect 300 300 700 700", 0.9)
send("color 90 200 130")
send("fill 500 500", 1.0)
send("move", 0.5)
grab(h, "rect_1_filled.png")

# 用真鼠标拖：从 (500,500) 拖到 (520,660)，期望 dx=20 dy=160
u32.SetForegroundWindow(h)
time.sleep(0.3)
sx, sy = screen_of(500, 500)
ex, ey = screen_of(520, 660)
u32.SetCursorPos(sx, sy); time.sleep(0.25)
u32.mouse_event(0x0002, 0, 0, 0, 0)          # LEFTDOWN
time.sleep(0.15)
for i in range(1, 21):
    u32.SetCursorPos(sx + (ex - sx) * i // 20, sy + (ey - sy) * i // 20)
    time.sleep(0.04)
time.sleep(0.2)
grab(h, "rect_2_dragging.png")               # 松手前截一张，看拖动中的黄虚线框
u32.mouse_event(0x0004, 0, 0, 0, 0)          # LEFTUP
time.sleep(0.5)
grab(h, "rect_2_moved.png")

send("save", 1.2)
send("quit", 0.4)
time.sleep(0.5)
p.kill(); log.close()

new = sorted(set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png"))) - before)
print("新导出:", new)
if new:
    im = Image.open(new[-1]).convert("RGBA")
    print("尺寸", im.size)
    for name, xy in [("原位置(400,400)", (400, 400)), ("新位置(520,660)", (520, 660)),
                     ("框左上角(300,300)", (300, 300)), ("框右下角(700,700)", (700, 700)),
                     ("空处(50,50)", (50, 50))]:
        print("  ", name, im.getpixel(xy))
print(open(os.path.join(OUT, "scanf_rect_move.log"), encoding="utf-8", errors="replace").read())

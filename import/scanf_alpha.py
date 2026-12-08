# -*- coding: utf-8 -*-
"""半透明像素一致性：载入带 alpha 的画布 -> 导出应为直通 alpha；再橡皮擦 -> 擦处透明、别处不变"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt, glob
from PIL import Image, ImageDraw

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP = r"D:\Evil Luce\x64\Release"
OUT = r"D:\Evil Luce\import"
u32 = ctypes.WinDLL("user32"); g32 = ctypes.WinDLL("gdi32")

cv = Image.new("RGBA", (1000, 1000), (0, 0, 0, 0))
d = ImageDraw.Draw(cv)
d.rectangle([150, 150, 450, 450], fill=(60, 200, 120, 255))
d.ellipse([120, 620, 360, 860], fill=(250, 250, 255, 140))
cv.save(os.path.join(OUT, "cv_a.png"))

OX, OY, S = 252.0, 50.0, 0.878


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


def scr(x, y):
    return (int(269 + OX + x * S), int(84 + OY + y * S))


logp = os.path.join(OUT, "scanf_alpha.log")
log = open(logp, "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid, "SDL_app", 1200)[0]
wr = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(wr))

p.stdin.write(("opencanvas " + os.path.join(OUT, "cv_a.png") + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(1.3)
before = set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png")))
p.stdin.write(b"save\n"); p.stdin.flush(); time.sleep(1.4)
grab(h, "alpha_01_canvas.png")

# 橡皮：控制台选工具，再真鼠标拖
p.stdin.write(b"erase\nwidth 40\n"); p.stdin.flush(); time.sleep(0.6)
u32.SetForegroundWindow(h); time.sleep(0.3)
u32.SetCursorPos(wr.left + 700, wr.top + 12); time.sleep(0.2)
u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.08); u32.mouse_event(0x0004, 0, 0, 0, 0); time.sleep(0.3)

a = scr(140, 740); b = scr(345, 740)
u32.SetCursorPos(*a); time.sleep(0.2)
u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.15)
for i in range(12):
    x = a[0] + (b[0] - a[0]) * i / 11.0
    u32.SetCursorPos(int(x), a[1]); time.sleep(0.05)
time.sleep(0.1)
u32.mouse_event(0x0004, 0, 0, 0, 0); time.sleep(0.5)
grab(h, "alpha_02_erased.png")
p.stdin.write(b"save\n"); p.stdin.flush(); time.sleep(1.5)
p.stdin.write(b"quit\n"); p.stdin.flush(); time.sleep(0.5)
p.kill(); log.close()

new = sorted(set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png"))) - before)
for f, tag in zip(new, ["1 载入画布", "2 擦过之后"]):
    im = Image.open(f).convert("RGBA")
    print(tag, os.path.basename(f),
          "\n   绿块", im.getpixel((300, 300)),
          "\n   半透明白(圆上半)", im.getpixel((240, 680)),
          "\n   擦带中心", im.getpixel((240, 740)),
          "\n   空白", im.getpixel((900, 900)))
print("---- log ----")
print(open(logp, encoding="utf-8", errors="replace").read()[-900:])

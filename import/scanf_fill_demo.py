# -*- coding: utf-8 -*-
"""填充演示：线框 + 一次点击灌色（头 / 身体 / 背景），出窗口截图和导出图"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt, glob
from PIL import Image

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
OUT = r"D:\Evil Luce\import"
u32 = ctypes.WinDLL("user32")
g32 = ctypes.WinDLL("gdi32")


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


log = open(os.path.join(OUT, "scanf_fill_demo.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid)


def send(cmd, wait=0.55):
    p.stdin.write((cmd + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(wait)


before = set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png")))

send("width 5")
send("color 32 34 40")
# 六边形头
hexp = [(500, 180), (604, 240), (604, 360), (500, 420), (396, 360), (396, 240)]
for i in range(6):
    a, b = hexp[i], hexp[(i + 1) % 6]
    send("line"); send("%d %d %d %d" % (a[0], a[1], b[0], b[1]))
# 梯形身体
body = [(410, 440), (590, 440), (630, 740), (370, 740)]
for i in range(4):
    a, b = body[i], body[(i + 1) % 4]
    send("line"); send("%d %d %d %d" % (a[0], a[1], b[0], b[1]))
grab(h, "fill_demo_0_wire.png")

send("color 250 214 180"); send("fill 500 300", 1.0)      # 脸
send("color 205 70 70");   send("fill 500 600", 1.0)      # 身体
send("color 58 62 72");    send("fill 80 120", 1.0)       # 背景
grab(h, "fill_demo_1_done.png")
send("save", 1.2)
send("quit", 0.4)
time.sleep(0.5)
p.kill(); log.close()

new = sorted(set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png"))) - before)
print("新导出:", new)
if new:
    im = Image.open(new[-1]).convert("RGBA")
    print("导出尺寸", im.size)
    for xy in [(500, 300), (500, 600), (80, 120), (999, 999)]:
        print("  ", xy, im.getpixel(xy))
print(open(os.path.join(OUT, "scanf_fill_demo.log"), encoding="utf-8", errors="replace").read())

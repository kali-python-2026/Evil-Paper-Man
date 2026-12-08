# -*- coding: utf-8 -*-
"""测试填充：画一个闭合曲线当墙 -> 灌色 -> 改色再灌同一块 -> 截图 + 存 PNG 验像素"""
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
    hdc = u32.GetWindowDC(hwnd)
    mdc = g32.CreateCompatibleDC(hdc)
    bmp = g32.CreateCompatibleBitmap(hdc, w, hgt)
    g32.SelectObject(mdc, bmp)
    ok = u32.PrintWindow(hwnd, mdc, 2)

    class BIH(ctypes.Structure):
        _fields_ = [("biSize", wt.DWORD), ("biWidth", wt.LONG), ("biHeight", wt.LONG),
                    ("biPlanes", wt.WORD), ("biBitCount", wt.WORD), ("biCompression", wt.DWORD),
                    ("biSizeImage", wt.DWORD), ("biXPelsPerMeter", wt.LONG), ("biYPelsPerMeter", wt.LONG),
                    ("biClrUsed", wt.DWORD), ("biClrImportant", wt.DWORD)]
    bi = BIH()
    bi.biSize = ctypes.sizeof(BIH); bi.biWidth = w; bi.biHeight = -hgt
    bi.biPlanes = 1; bi.biBitCount = 32; bi.biCompression = 0
    buf = ctypes.create_string_buffer(w * hgt * 4)
    got = g32.GetDIBits(mdc, bmp, 0, hgt, buf, ctypes.byref(bi), 0)
    img = Image.frombuffer("RGBA", (w, hgt), buf, "raw", "BGRA", 0, 1).convert("RGB")
    img.save(os.path.join(OUT, path))
    g32.DeleteObject(bmp); g32.DeleteDC(mdc); u32.ReleaseDC(hwnd, hdc)
    print("抓窗", path, w, hgt, "rows", got, "ok", ok)
    return img


def analyze(path):
    im = Image.open(path).convert("RGBA")
    w, h = im.size
    px = im.load()
    from collections import Counter
    c = Counter()
    for y in range(h):
        for x in range(w):
            c[px[x, y]] += 1
    print("PNG", os.path.basename(path), w, h)
    for col, n in c.most_common(6):
        print("   ", col, n)
    # 中心那一整块是不是不透明纯色
    print("   中心(500,480):", px[500, 480], " 角落(2,2):", px[2, 2], " (997,997):", px[997, 997])


log = open(os.path.join(OUT, "scanf_fill.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid)


def send(cmd, wait=0.7):
    p.stdin.write((cmd + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(wait)

before = set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png")))

send("width 4")
send("color 60 150 240")
send("line")
send("300 300 700 300")
send("line")
send("700 300 700 700")
send("line")
send("700 700 300 700")
send("line")
send("300 700 300 300", 1.0)                         # 四条直线首尾相接 = 闭合的方框墙
grab(h, "fill_00_wall.png")

send("color 245 190 70")
send("fill 500 500", 1.2)                            # 第一次灌：黄，框内
grab(h, "fill_01_yellow.png")

send("color 90 200 130")
send("fill 500 500", 1.2)                            # 同一块再灌：绿（旧填充不当墙）
grab(h, "fill_02_green.png")

send("fill 20 20", 1.2)                               # 外侧灌（应灌满框外所有空白）
grab(h, "fill_03_outside.png")

send("save", 1.2)
send("quit", 0.5)
time.sleep(0.6)
p.kill()
log.close()

new = sorted(set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png"))) - before)
print("新导出:", new)
if new:
    analyze(new[-1])
print("---- log ----")
print(open(os.path.join(OUT, "scanf_fill.log"), encoding="utf-8", errors="replace").read())

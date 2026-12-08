# -*- coding: utf-8 -*-
"""验方头：默认方头（切在端点），对比圆头；再放大到 8x 看屏幕上还有没有圆弧"""
import subprocess, time, os, glob, ctypes, ctypes.wintypes as wt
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
    im = Image.frombuffer("RGBA", (w, hgt), buf, "raw", "BGRA", 0, 1).convert("RGB")
    im.save(os.path.join(OUT, path))
    g32.DeleteObject(bmp); g32.DeleteDC(mdc); u32.ReleaseDC(hwnd, hdc)
    return im


log = open(os.path.join(OUT, "scanf_caps.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid)


def send(cmd, wait=0.55):
    p.stdin.write((cmd + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(wait)


before = set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png")))
send("width 1")
send("color 255 60 60")
send("line"); send("500 300 700 300", 0.8)     # 1px 横线
send("line"); send("500 450 600 550", 0.8)     # 1px 45°
send("width 8")
send("color 60 200 255")
send("line"); send("200 700 400 700", 0.8)     # 宽 8 横线
send("save", 1.2)
send("cap round", 0.4)
send("save", 1.2)                              # 同一份内容、圆头对照
send("cap square", 0.4)
send("zoom 8", 0.8)
send("fit", 0.3)
send("zoom 8", 0.8)
grab(h, "caps_z8.png")
send("quit", 0.3)
time.sleep(0.4)
p.kill(); log.close()

new = sorted(set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png"))) - before)
sq, rd = new[0], new[1]
print("方头导出:", sq)
print("圆头导出:", rd)


def dump(im, x0, x1, y0, y1, title):
    px = im.load()
    print("\n" + title)
    print("      " + "".join("%2d" % x for x in range(x0, x1 + 1)))
    for y in range(y0, y1 + 1):
        row = ""
        for x in range(x0, x1 + 1):
            a = px[x, y][3]
            row += " #" if a > 200 else (" +" if a > 0 else " .")
        print("%5d " % y + row)


A = Image.open(sq).convert("RGBA")
B = Image.open(rd).convert("RGBA")


def stat(im, name):
    px = im.load()
    n = semi = 0
    xs = []
    for y in range(1000):
        for x in range(1000):
            if px[x, y][3] > 200:
                n += 1; xs.append((x, y))
            elif px[x, y][3] > 0:
                semi += 1
    print("%s: 不透明 %d, 半透明 %d" % (name, n, semi))
    return xs


stat(A, "方头版")
stat(B, "圆头版")

dump(A, 494, 506, 296, 304, "方头 1px 横线 左端 (500,300)")
dump(A, 694, 706, 296, 304, "方头 1px 横线 右端 (700,300)")
dump(B, 694, 706, 296, 304, "圆头 1px 横线 右端（对照）")
dump(A, 594, 606, 544, 556, "方头 1px 45° 终点 (600,550)")
dump(A, 494, 506, 444, 456, "方头 1px 45° 起点 (500,450)")
dump(A, 194, 210, 694, 706, "方头 宽 8 横线 左端 (200,700)")
dump(B, 194, 210, 694, 706, "圆头 宽 8 横线 左端（对照）")
print(open(os.path.join(OUT, "scanf_caps.log"), encoding="utf-8", errors="replace").read()[-600:])

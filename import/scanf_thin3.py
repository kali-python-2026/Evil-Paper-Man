# -*- coding: utf-8 -*-
"""屏幕上看到的 1px 线：默认缩放 0.868x 和 zoom 2 各抓一张，看端头在屏幕上占几个像素"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt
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


def report(img, tag):
    px = img.load(); W, H = img.size
    hits = [(x, y) for y in range(H) for x in range(W)
            if px[x, y][0] > 150 and px[x, y][1] < 120 and px[x, y][2] < 120]
    if not hits:
        print(tag, "屏幕上找不到线的像素"); return
    xs = [h[0] for h in hits]; ys = [h[1] for h in hits]
    rows = {}
    for x, y in hits:
        rows.setdefault(y, []).append(x)
    print("\n%s  命中 %d 像素  屏幕 x %d..%d  y %d..%d  占 %d 行"
          % (tag, len(hits), min(xs), max(xs), min(ys), max(ys), len(rows)))
    for y in sorted(rows):
        print("   y=%d  %d 个  x %d..%d" % (y, len(rows[y]), min(rows[y]), max(rows[y])))


log = open(os.path.join(OUT, "scanf_thin3.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid)


def send(cmd, wait=0.55):
    p.stdin.write((cmd + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(wait)


send("width 1")
send("color 255 60 60")
send("line")
send("400 300 600 300", 0.8)
send("color 60 200 255")
send("line")
send("400 340 400 440", 0.8)      # 竖线，验证纵向上端头

report(grab(h, "thin_screen_z1.png"), "默认 zoom 1（缩放 0.868x）")
send("zoom 2", 0.7)
report(grab(h, "thin_screen_z2.png"), "zoom 2（缩放 1.736x）")
send("quit", 0.3)
time.sleep(0.4)
p.kill(); log.close()

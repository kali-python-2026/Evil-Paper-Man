# -*- coding: utf-8 -*-
"""验像素视图：zoom 8 下 1px 斜线/横线是否是方块像素、端头是否方"""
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


log = open(os.path.join(OUT, "scanf_pix.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid)


def send(cmd, wait=0.5):
    p.stdin.write((cmd + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(wait)


send("width 1")
send("color 255 60 60")
send("line"); send("500 300 700 300", 0.8)     # 1px 横线
send("line"); send("500 450 600 550", 0.8)     # 1px 45°
send("width 8")
send("color 60 200 255")
send("line"); send("200 700 400 700", 0.8)
send("zoom 8", 0.7); send("fit", 0.3); send("zoom 8", 0.8)
grab(h, "pix_z8.png")
send("pixelview off", 0.6)
grab(h, "pix_z8_off.png")
send("pixelview on", 0.5)
send("zoom 3", 0.7); send("fit", 0.3); send("zoom 3", 0.8)
grab(h, "pix_z3.png")
send("zoom 1", 0.6); send("fit", 0.4)
grab(h, "pix_z1.png")
send("quit", 0.3)
time.sleep(0.4)
p.kill(); log.close()
print(open(os.path.join(OUT, "scanf_pix.log"), encoding="utf-8", errors="replace").read()[-400:])

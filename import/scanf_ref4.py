# -*- coding: utf-8 -*-
"""用 PrintWindow 直接抓 Scanf 自己的窗口内容（不受其它窗口遮挡）"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt
from PIL import Image

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
OUT = r"D:\Evil Luce\import"
REF = os.path.join(OUT, "ref_test.png")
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
    ok = u32.PrintWindow(hwnd, mdc, 2)     # 2 = PW_RENDERFULLCONTENT
    class BITMAPINFOHEADER(ctypes.Structure):
        _fields_ = [("biSize", wt.DWORD), ("biWidth", wt.LONG), ("biHeight", wt.LONG),
                    ("biPlanes", wt.WORD), ("biBitCount", wt.WORD), ("biCompression", wt.DWORD),
                    ("biSizeImage", wt.DWORD), ("biXPelsPerMeter", wt.LONG), ("biYPelsPerMeter", wt.LONG),
                    ("biClrUsed", wt.DWORD), ("biClrImportant", wt.DWORD)]
    bi = BITMAPINFOHEADER()
    bi.biSize = ctypes.sizeof(BITMAPINFOHEADER); bi.biWidth = w; bi.biHeight = -hgt
    bi.biPlanes = 1; bi.biBitCount = 32; bi.biCompression = 0
    buf = ctypes.create_string_buffer(w * hgt * 4)
    got = g32.GetDIBits(mdc, bmp, 0, hgt, buf, ctypes.byref(bi), 0)
    img = Image.frombuffer("RGBA", (w, hgt), buf, "raw", "BGRA", 0, 1).convert("RGB")
    img.save(os.path.join(OUT, path))
    g32.DeleteObject(bmp); g32.DeleteDC(mdc); u32.ReleaseDC(hwnd, hdc)
    print("抓窗", path, w, hgt, "rows", got, "ok", ok)
    return img


log = open(os.path.join(OUT, "scanf_ref4.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid)
cr = wt.RECT(); u32.GetClientRect(h, ctypes.byref(cr))
pt = wt.POINT(0, 0); u32.ClientToScreen(h, ctypes.byref(pt))

def send(cmd, wait=0.8):
    p.stdin.write((cmd + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(wait)

def avg(img):
    ox, oy = pt.x - (pt.x - 8), 0
    # 客户区在窗口截图里的偏移
    wr = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(wr))
    ox, oy = pt.x - wr.left, pt.y - wr.top
    side = min(cr.right, cr.bottom - 60) - 20
    x0 = ox + (cr.right - side) // 2
    y0 = oy + 60 + (cr.bottom - 60 - side) // 2
    patch = img.crop((x0, y0, x0 + side, y0 + side))
    px = list(patch.getdata())
    return tuple(sum(c[i] for c in px) // len(px) for i in range(3))

time.sleep(0.5)
im0 = grab(h, "ref4_none.png"); print("  none 均色", avg(im0))
send('open %s' % REF, 1.2)
im1 = grab(h, "ref4_42.png");  print("  42%  均色", avg(im1))
send("refalpha 100", 0.7)
im2 = grab(h, "ref4_100.png"); print("  100% 均色", avg(im2))
send("refalpha 12", 0.7)
im3 = grab(h, "ref4_12.png");  print("  12%  均色", avg(im3))
send("unref", 0.7)
im4 = grab(h, "ref4_off.png"); print("  off  均色", avg(im4))
p.kill(); log.close()

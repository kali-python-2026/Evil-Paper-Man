# -*- coding: utf-8 -*-
"""定位：屏幕上的 1px 竖线/横线相对 ox/oy 的可画布坐标；像素视图 开 vs 关 各测一次"""
import subprocess, time, os, glob, ctypes, ctypes.wintypes as wt, re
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


logp = os.path.join(OUT, "scanf_probe.log")
log = open(logp, "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid)


def send(cmd, wait=0.5):
    p.stdin.write((cmd + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(wait)


def state():
    send("state", 0.45)
    txt = open(logp, encoding="utf-8", errors="replace").read()
    m = re.findall(r"\[视图\] zoom=([\d.]+) scale=([\d.]+) ox=(-?[\d.]+) oy=(-?[\d.]+)", txt)
    return [float(x) for x in m[-1]]


send("clear", 0.4)
send("color 255 60 60")
send("width 1")
send("line"); send("500 300 500 700", 0.8)      # 1px 竖线 x=500
send("line"); send("300 500 700 500", 0.8)      # 1px 横线 y=500
send("zoom 16", 0.8)
u32.SetCursorPos(20, 1000)                       # 鼠标移出画布，别挡
time.sleep(0.4)
z, s, ox, oy = state()
print("state zoom=%.2f scale=%.2f ox=%.2f oy=%.2f" % (z, s, ox, oy))
I1 = grab(h, "probe_pix.png")
send("pixelview off", 0.6)
send("state", 0.4)
z, s, ox, oy = state()
print("state(off) scale=%.2f ox=%.2f oy=%.2f" % (s, ox, oy))
I2 = grab(h, "probe_vec.png")
send("quit", 0.3)
time.sleep(0.4)
p.kill(); log.close()


def edges(img, y=None, x=None):
    px = img.load()
    if y is not None:
        xs = [x for x in range(img.width) if px[x, y][0] > 180 and px[x, y][1] < 120]
        return (min(xs), max(xs)) if xs else None
    ys = [yy for yy in range(img.height) if px[x, yy][0] > 180 and px[x, yy][1] < 120]
    return (min(ys), max(ys)) if ys else None


for name, im in (("像素视图(pix)", I1), ("几何直画(vec)", I2)):
    # 竖线：在 y 约为 canvas 600 处横扫（避开十字/其它）
    ypix = int(oy + 480 * s)
    e = edges(im, y=ypix)
    print("%s 竖线 屏幕 x=%s -> 画布 x=(%.3f .. %.3f)" % (name, e, (e[0] - ox) / s, (e[1] + 1 - ox) / s))
    xpix = int(ox + 480 * s)
    e2 = edges(im, x=xpix)
    print("%s 横线 屏幕 y=%s -> 画布 y=(%.3f .. %.3f)" % (name, e2, (e2[0] - oy) / s, (e2[1] + 1 - oy) / s))


# -*- coding: utf-8 -*-
"""验矩形方角：导出像素图 + zoom 8 屏幕（像素视图）"""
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


log = open(os.path.join(OUT, "scanf_rectcorner.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid)


def send(cmd, wait=0.5):
    p.stdin.write((cmd + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(wait)


before = set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png")))
send("width 8")
send("color 120 220 150")
send("rect 300 300 700 700", 0.9)     # 宽 8 的框，看左上角
send("width 1")
send("color 255 60 60")
send("rect 200 800 400 900", 0.9)     # 1px 框，看左上角
send("save", 1.3)
send("zoom 24", 0.8); send("fit", 0.3); send("zoom 24", 0.9)   # 拉到最大附近看角
grab(h, "rectcorner_z24.png")
send("zoom 8", 0.7); send("fit", 0.3); send("zoom 8", 0.8)
grab(h, "rectcorner_z8.png")
send("quit", 0.3)
time.sleep(0.4)
p.kill(); log.close()

new = sorted(set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png"))) - before)
print("导出:", new[-1])
im = Image.open(new[-1]).convert("RGBA")
px = im.load()


def dump(x0, x1, y0, y1, title):
    print("\n" + title)
    print("      " + "".join("%2d" % (x % 100) for x in range(x0, x1 + 1)))
    for y in range(y0, y1 + 1):
        row = ""
        for x in range(x0, x1 + 1):
            a = px[x, y][3]
            row += " #" if a > 200 else (" +" if a > 0 else " .")
        print("%5d " % y + row)


dump(294, 310, 294, 310, "宽 8 框 左上角 (300,300)")
dump(196, 206, 796, 806, "1px 框 左上角 (200,800)")
dump(694, 706, 694, 706, "宽 8 框 右下角 (700,700)")

# 角部特写拼图：导出 12x
K = 12
c1 = im.crop((292, 292, 314, 314)).resize((22 * K, 22 * K), Image.NEAREST)
c2 = im.crop((686, 686, 714, 714)).resize((28 * K, 28 * K), Image.NEAREST)
W = c1.width + c2.width + 60
canvas = Image.new("RGB", (W, c1.height + 40), (30, 30, 34))
canvas.paste(c1.convert("RGB"), (20, 20))
canvas.paste(c2.convert("RGB"), (c1.width + 40, 20))
canvas.save(os.path.join(OUT, "rectcorner_crop.png"))
print("rectcorner_crop.png", canvas.size)
print(open(os.path.join(OUT, "scanf_rectcorner.log"), encoding="utf-8", errors="replace").read()[-500:])

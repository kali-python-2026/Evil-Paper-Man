# -*- coding: utf-8 -*-
"""验半像素对齐：1px 横线 y=519 是否落在 519 行；3px、2px 对照；窄框角是否还是方"""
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


log = open(os.path.join(OUT, "scanf_align.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid)


def send(cmd, wait=0.5):
    p.stdin.write((cmd + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(wait)


before = set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png")))
send("clear", 0.4)
send("width 1")
send("color 255 60 60")
send("line"); send("275 519 279 519", 0.8)      # 用户截图里那条
send("line"); send("519 300 519 340", 0.8)      # 1px 竖线 x=519
send("width 3")
send("color 60 200 255")
send("line"); send("275 600 379 600", 0.8)      # 3px 横线 y=600
send("width 2")
send("color 255 220 90")
send("line"); send("275 700 379 700", 0.8)      # 2px 横线 y=700
send("width 1")
send("color 120 220 150")
send("rect 600 300 700 400", 0.9)               # 1px 框，角要方
send("save", 1.3)
send("zoom 64", 0.9)
grab(h, "align_z64.png")
send("quit", 0.3)
time.sleep(0.4)
p.kill(); log.close()

new = sorted(set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png"))) - before)
print("导出:", new[-1])
im = Image.open(new[-1]).convert("RGBA")
px = im.load()


def rows(x, y0, y1):
    out = []
    for y in range(y0, y1 + 1):
        out.append((y, px[x, y][3]))
    return out


print("\n1px 横线 y=519，列 277 的各行 alpha：", rows(277, 515, 523))
print("1px 竖线 x=519，行 320 各列 alpha：", [(x, px[x, 320][3]) for x in range(515, 523)])
print("3px 横线 y=600，列 300 的各行 alpha：", rows(300, 595, 605))
print("2px 横线 y=700，列 300 的各行 alpha：", rows(300, 695, 705))


def dump(x0, x1, y0, y1, title):
    print("\n" + title)
    print("      " + "".join("%2d" % (x % 100) for x in range(x0, x1 + 1)))
    for y in range(y0, y1 + 1):
        row = ""
        for x in range(x0, x1 + 1):
            a = px[x, y][3]
            row += " #" if a > 200 else (" +" if a > 0 else " .")
        print("%5d " % y + row)


dump(272, 282, 515, 523, "1px 横线 左端 (275,519)")
dump(596, 606, 296, 306, "1px 框 左上角 (600,300)")
print(open(os.path.join(OUT, "scanf_align.log"), encoding="utf-8", errors="replace").read()[-420:])

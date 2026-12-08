# -*- coding: utf-8 -*-
"""收尾冒烟：超大图裁左上 + 画布+参考图共存 + 画笔迹 + 导出核对 + 顶栏截图"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt, glob
from PIL import Image, ImageDraw

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP = r"D:\Evil Luce\x64\Release"
OUT = r"D:\Evil Luce\import"
u32 = ctypes.WinDLL("user32"); g32 = ctypes.WinDLL("gdi32")

big = Image.new("RGBA", (1400, 1200), (0, 0, 0, 0))
d = ImageDraw.Draw(big)
d.rectangle([0, 0, 999, 999], fill=(90, 60, 200, 255))      # 裁进画布的部分：紫
d.rectangle([1000, 0, 1399, 999], fill=(255, 0, 0, 255))    # 超出右边的部分：红，应被裁掉
d.rectangle([200, 200, 400, 400], fill=(40, 220, 180, 255))
big.save(os.path.join(OUT, "cv_big.png"))

rf = Image.new("RGBA", (1000, 1000), (240, 240, 120, 255))
rf.save(os.path.join(OUT, "ref_y.png"))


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


logp = os.path.join(OUT, "scanf_smoke.log")
log = open(logp, "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid, "SDL_app", 1200)[0]
wr = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(wr))

p.stdin.write(("open " + os.path.join(OUT, "ref_y.png") + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(1.0)
p.stdin.write(("opencanvas " + os.path.join(OUT, "cv_big.png") + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(1.4)
p.stdin.write(b"width 12\ncolor 250 30 60\nline\n600 600 950 900\n"); p.stdin.flush(); time.sleep(1.0)
grab(h, "sm_01_scene.png")
before = set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png")))
p.stdin.write(b"save\n"); p.stdin.flush(); time.sleep(1.5)
p.stdin.write(b"quit\n"); p.stdin.flush(); time.sleep(0.5)
p.kill(); log.close()

new = sorted(set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png"))) - before)
im = Image.open(new[0]).convert("RGBA")
print("导出", os.path.basename(new[0]),
      "\n  紫底(50,50)", im.getpixel((50, 50)),
      "\n  青色块(300,300)", im.getpixel((300, 300)),
      "\n  右侧(1100,500)超出被裁->空", im.getpixel((1100 % 1000, 500)),
      "\n  红笔迹(800,800)", im.getpixel((800, 800)),
      "\n  空白(950,100)", im.getpixel((950, 100)))
print("---- log ----")
print(open(logp, encoding="utf-8", errors="replace").read()[-800:])

# -*- coding: utf-8 -*-
"""回归：M 搬过像素之后再橡皮，必须能擦掉补丁（旧逻辑会只擦底图，补丁留在上面）"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt, glob
from PIL import Image

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP = r"D:\Evil Luce\x64\Release"
OUT = r"D:\Evil Luce\import"
u32 = ctypes.WinDLL("user32"); g32 = ctypes.WinDLL("gdi32")
OX, OY, S = 252.0, 50.0, 0.878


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


def scr(x, y):
    return (int(269 + OX + x * S), int(84 + OY + y * S))


def drag(h, a, b, steps=12):
    u32.SetCursorPos(*scr(*a)); time.sleep(0.2)
    u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.15)
    for i in range(steps + 1):
        x = a[0] + (b[0] - a[0]) * i / float(steps)
        y = a[1] + (b[1] - a[1]) * i / float(steps)
        u32.SetCursorPos(*scr(x, y)); time.sleep(0.05)
    time.sleep(0.1)
    u32.mouse_event(0x0004, 0, 0, 0, 0); time.sleep(0.4)


logp = os.path.join(OUT, "scanf_eraftermove.log")
log = open(logp, "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid, "SDL_app", 1200)[0]
wr = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(wr))

p.stdin.write(("opencanvas " + os.path.join(OUT, "cv_a.png") + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(1.3)
p.stdin.write(b"rect\nwidth 4\ncolor 250 250 250\n100 100 500 500\n"); p.stdin.flush(); time.sleep(1.0)
grab(h, "em_01_rect.png")

u32.SetForegroundWindow(h); time.sleep(0.3)
u32.SetCursorPos(wr.left + 700, wr.top + 12); time.sleep(0.2)
u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.08); u32.mouse_event(0x0004, 0, 0, 0, 0); time.sleep(0.3)

p.stdin.write(b"move\n"); p.stdin.flush(); time.sleep(0.6)
drag(h, (300, 300), (350, 300))     # M 搬像素（框内一起走，+50）
grab(h, "em_02_moved.png")

p.stdin.write(b"erase\nwidth 40\n"); p.stdin.flush(); time.sleep(0.6)
drag(h, (390, 300), (470, 300))     # 擦补丁中部
grab(h, "em_03_erased.png")
before = set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png")))
p.stdin.write(b"save\n"); p.stdin.flush(); time.sleep(1.5)
p.stdin.write(b"quit\n"); p.stdin.flush(); time.sleep(0.5)
p.kill(); log.close()

new = sorted(set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png"))) - before)
im = Image.open(new[0]).convert("RGBA")
print("导出", os.path.basename(new[0]),
      "\n  原位左边缘(170,300) 应空", im.getpixel((170, 300)),
      "\n  搬后中间(250,300) 应绿", im.getpixel((250, 300)),
      "\n  擦带(430,300) 应透明", im.getpixel((430, 300)),
      "\n  擦带外(485,300) 应绿", im.getpixel((485, 300)))
print("---- log ----")
print(open(logp, encoding="utf-8", errors="replace").read()[-900:])

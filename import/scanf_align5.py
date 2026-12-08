# -*- coding: utf-8 -*-
"""zoom 64 演示：起点标记 + 虚线预览 vs 落笔后的笔迹，裁起点附近放大"""
import subprocess, time, os, glob, ctypes, ctypes.wintypes as wt
from PIL import Image, ImageDraw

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


log = open(os.path.join(OUT, "scanf_align5.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid)
wr = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(wr))
WL, WT = wr.left, wr.top


def send(cmd, wait=0.5):
    p.stdin.write((cmd + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(wait)


send("clear", 0.4)
send("line", 0.4)
send("width 1")
send("color 255 60 60")
send("zoom 64", 0.9)
send("state", 0.4)

cx, cy = (wr.left + wr.right) // 2, (wr.top + wr.bottom) // 2
u32.SetForegroundWindow(h); time.sleep(0.15)
u32.SetCursorPos(cx - 150, cy - 100); time.sleep(0.25)
u32.mouse_event(0x0002, 0, 0, 0, 0); u32.mouse_event(0x0004, 0, 0, 0, 0)
time.sleep(0.8)
u32.SetCursorPos(cx + 250, cy - 100); time.sleep(0.7)
A = grab(h, "align5_before.png")
u32.mouse_event(0x0002, 0, 0, 0, 0); u32.mouse_event(0x0004, 0, 0, 0, 0)
time.sleep(0.8)
u32.SetCursorPos(cx + 250, cy - 400); time.sleep(0.5)
B = grab(h, "align5_after.png")
send("quit", 0.3)
time.sleep(0.4)
p.kill(); log.close()
txt = open(os.path.join(OUT, "scanf_align5.log"), encoding="utf-8", errors="replace").read()
print([l for l in txt.splitlines() if "[视图]" in l or "直线 #" in l or "待定" in l])

bx = cx - WL; by = cy - WT - 100
pad_x, pad_y = 150, 90
cb = A.crop((bx - pad_x, by - pad_y, bx + pad_x, by + pad_y))
ca = B.crop((bx - pad_x, by - pad_y, bx + pad_x, by + pad_y))
K = 3
cb = cb.resize((cb.width * K, cb.height * K), Image.NEAREST)
ca = ca.resize((ca.width * K, ca.height * K), Image.NEAREST)
W = cb.width * 2 + 60
H = cb.height + 70
canvas = Image.new("RGB", (W, H), (30, 30, 34))
canvas.paste(cb, (20, 50)); canvas.paste(ca, (cb.width + 40, 50))
d = ImageDraw.Draw(canvas)
d.text((20, 24), "BEFORE click 2  (marker + dashed + preview)", fill=(120, 220, 255))
d.text((cb.width + 40, 24), "AFTER  (real stroke)", fill=(255, 140, 140))
canvas.save(os.path.join(OUT, "align5_cmp.png"))
print("align5_cmp.png", canvas.size)

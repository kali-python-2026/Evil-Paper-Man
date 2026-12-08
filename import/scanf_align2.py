# -*- coding: utf-8 -*-
"""真鼠标：zoom 64 下点起点 -> 拖 -> 落笔，前后各抓一张，看起点标记和笔迹是否重合"""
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


log = open(os.path.join(OUT, "scanf_align2.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid)
wr = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(wr))
print("窗口:", wr.left, wr.top, wr.right, wr.bottom)


def send(cmd, wait=0.5):
    p.stdin.write((cmd + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(wait)


def click_at(cx, cy, wait=0.7):
    u32.SetForegroundWindow(h)
    time.sleep(0.15)
    u32.SetCursorPos(cx, cy)
    time.sleep(0.2)
    u32.mouse_event(0x0002, 0, 0, 0, 0)
    u32.mouse_event(0x0004, 0, 0, 0, 0)
    time.sleep(wait)


send("clear", 0.4)
send("width 1")
send("color 255 60 60")
send("zoom 64", 0.9)

# 画布中心附近点起点
cx, cy = (wr.left + wr.right) // 2, (wr.top + wr.bottom) // 2
click_at(cx - 60, cy)
u32.SetCursorPos(cx + 200, cy)
time.sleep(0.6)
grab(h, "align2_before.png")
u32.mouse_event(0x0002, 0, 0, 0, 0)
u32.mouse_event(0x0004, 0, 0, 0, 0)
time.sleep(0.8)
grab(h, "align2_after.png")
send("quit", 0.3)
time.sleep(0.4)
p.kill(); log.close()
print(open(os.path.join(OUT, "scanf_align2.log"), encoding="utf-8", errors="replace").read()[-500:])

# 对比拼图：前后各裁起点附近
b = Image.open(os.path.join(OUT, "align2_before.png")).convert("RGB")
a = Image.open(os.path.join(OUT, "align2_after.png")).convert("RGB")
bx = cx - wr.left; by = cy - wr.top
pad = 110
cb = b.crop((bx - pad, by - pad, bx + pad, by + pad)).resize((2 * pad * 2, 2 * pad * 2), Image.NEAREST)
ca = a.crop((bx - pad, by - pad, bx + pad, by + pad)).resize((2 * pad * 2, 2 * pad * 2), Image.NEAREST)
W = cb.width * 2 + 60
canvas = Image.new("RGB", (W, cb.height + 50), (30, 30, 34))
canvas.paste(cb, (20, 30))
canvas.paste(ca, (cb.width + 40, 30))
canvas.save(os.path.join(OUT, "align2_cmp.png"))
print("align2_cmp.png", canvas.size)

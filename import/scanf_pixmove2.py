# -*- coding: utf-8 -*-
"""像素拖动 + 放大 8 倍：确认搬走的像素在屏幕上仍是硬边方块（和导出一致）"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt, glob, re
from PIL import Image

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP = r"D:\Evil Luce\x64\Release"
OUT = r"D:\Evil Luce\import"
u32 = ctypes.WinDLL("user32")
g32 = ctypes.WinDLL("gdi32")
G = {"ox": 252.0, "oy": 50.0, "scale": 0.878}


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
    Image.frombuffer("RGBA", (w, hgt), buf, "raw", "BGRA", 0, 1).convert("RGB").save(os.path.join(OUT, path))
    g32.DeleteObject(bmp); g32.DeleteDC(mdc); u32.ReleaseDC(hwnd, hdc)


logp = os.path.join(OUT, "scanf_pixmove2.log")
log = open(logp, "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid)
pt = wt.POINT(0, 0); u32.ClientToScreen(h, ctypes.byref(pt))
wr = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(wr))


def send(cmd, wait=0.6):
    p.stdin.write((cmd + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(wait)


def screen_of(cx, cy):
    return int(pt.x + G["ox"] + cx * G["scale"]), int(pt.y + G["oy"] + cy * G["scale"])


send("width 6"); send("color 120 200 250"); send("rect 380 380 620 620", 0.9)
send("color 245 205 90"); send("fill 400 400", 1.4)
send("width 10"); send("color 235 80 90"); send("line"); send("420 500 580 500", 0.9)
send("state", 0.5)
log.flush()
m = re.findall(r"\[视图\] zoom=([\d.]+) scale=([\d.]+) ox=([\d.]+) oy=([\d.]+)",
               open(logp, encoding="utf-8", errors="replace").read())
if m:
    z, sc, ox, oy = m[-1]
    G["scale"], G["ox"], G["oy"] = float(sc), float(ox), float(oy)

before = set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png")))
send("move", 0.4)
sx, sy = screen_of(500, 450)
ex, ey = screen_of(560, 450)
u32.SetForegroundWindow(h); time.sleep(0.3)
u32.SetCursorPos(wr.left + 700, wr.top + 12); time.sleep(0.2)
u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.08)
u32.mouse_event(0x0004, 0, 0, 0, 0); time.sleep(0.3)
u32.SetForegroundWindow(h); time.sleep(0.2)
u32.SetCursorPos(sx, sy); time.sleep(0.25)
u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.15)
for i in range(1, 16):
    u32.SetCursorPos(sx + (ex - sx) * i // 15, sy)
    time.sleep(0.04)
time.sleep(0.2)
u32.mouse_event(0x0004, 0, 0, 0, 0); time.sleep(0.5)
grab(h, "pixmove2_done.png")
send("save", 1.3)

send("zoom 8", 0.8)
grab(h, "pixmove2_zoom8.png")
send("state", 0.5)
send("quit", 0.4)
time.sleep(0.5)
p.kill(); log.close()

new = sorted(set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png"))) - before)
print("新导出:", new)
if new:
    im = Image.open(new[-1]).convert("RGBA")
    for name, xy in [("新红线(500,500)", (500, 500)), ("旧红线(450,500)", (450, 500)),
                     ("洞(390,500)", (390, 500)), ("框右(617,500)", (617, 500))]:
        print("   ", name, im.getpixel(xy))
print(open(logp, encoding="utf-8", errors="replace").read()[-1200:])

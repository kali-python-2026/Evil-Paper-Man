# -*- coding: utf-8 -*-
"""橡皮：框 + 填充 + 直线，X 工具拖两笔（一笔擦中间、一笔横穿框边），核对导出像素与撤销"""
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


logp = os.path.join(OUT, "scanf_erase.log")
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


def drag(cx0, cy0, cx1, cy1, tag=None):
    sx, sy = screen_of(cx0, cy0)
    ex, ey = screen_of(cx1, cy1)
    u32.SetForegroundWindow(h); time.sleep(0.25)
    u32.SetCursorPos(wr.left + 700, wr.top + 12); time.sleep(0.2)
    u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.08)
    u32.mouse_event(0x0004, 0, 0, 0, 0); time.sleep(0.3)
    u32.SetForegroundWindow(h); time.sleep(0.2)
    u32.SetCursorPos(sx, sy); time.sleep(0.25)
    u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.15)
    for i in range(1, 21):
        u32.SetCursorPos(sx + (ex - sx) * i // 20, sy + (ey - sy) * i // 20)
        time.sleep(0.03)
    time.sleep(0.2)
    if tag:
        grab(h, tag + "_dragging.png")
    u32.mouse_event(0x0004, 0, 0, 0, 0); time.sleep(0.45)
    if tag:
        grab(h, tag + "_done.png")


before = set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png")))

# 内容：框 + 框内填充 + 一条红线
send("width 6"); send("color 120 200 250"); send("rect 300 300 700 700", 0.9)
send("color 245 205 90"); send("fill 320 320", 1.4)
send("width 10"); send("color 235 80 90"); send("line"); send("350 560 650 560", 0.9)
send("state", 0.5)
log.flush()
m = re.findall(r"\[视图\] zoom=[\d.]+ scale=([\d.]+) ox=([\d.]+) oy=([\d.]+)",
               open(logp, encoding="utf-8", errors="replace").read())
if m:
    sc, ox, oy = m[-1]
    G["scale"], G["ox"], G["oy"] = float(sc), float(ox), float(oy)
grab(h, "erase_00_before.png")

# 橡皮：粗细 20，先横擦中间，再竖擦穿过上框边
send("width 20"); send("erase", 0.5)
drag(360, 450, 640, 450, "erase_01_band")
drag(600, 250, 600, 340, "erase_02_frame")
send("save", 1.4)
send("state", 0.4)

# 撤销两笔 → 应该回到矢量状态
send("undo", 0.8)
send("undo", 0.9)
grab(h, "erase_03_undo.png")
send("save", 1.4)
send("quit", 0.4)
time.sleep(0.5)
p.kill(); log.close()

new = sorted(set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png"))) - before)
print("新导出:", new)
for f in new:
    im = Image.open(f).convert("RGBA")
    print(os.path.basename(f))
    for name, xy in [("擦过的带(500,450)", (500, 450)), ("带边外(500,470)", (500, 470)),
                     ("红线上(500,560)", (500, 560)), ("框被擦处(600,300)", (600, 300)),
                     ("框没擦处(400,300)", (400, 300)), ("框内(450,430)", (450, 430))]:
        print("   ", name, im.getpixel(xy))
print("---- log ----")
print(open(logp, encoding="utf-8", errors="replace").read()[-1500:])

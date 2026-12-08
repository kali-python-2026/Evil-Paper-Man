# -*- coding: utf-8 -*-
"""矩形框内「所有像素」拖动：D 画框 + 填充 + 两条直线 + 内部空心矩形，
   用 M 在框内拖 60 格，核对导出图上旧位置空、新位置有、框本身原地不动；再 undo 核对整份还原"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt, glob, re
from PIL import Image

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP = r"D:\Evil Luce\x64\Release"
OUT = r"D:\Evil Luce\import"
u32 = ctypes.WinDLL("user32")
g32 = ctypes.WinDLL("gdi32")
WIN_W, WIN_H, TOP = 1382, 928, 60
SCALE = min(WIN_W / 1000.0, (WIN_H - TOP) / 1000.0)
OX = (WIN_W - 1000.0 * SCALE) * 0.5
OY = TOP + ((WIN_H - TOP) - 1000.0 * SCALE) * 0.5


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


logp = os.path.join(OUT, "scanf_pixmove.log")
log = open(logp, "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid)
pt = wt.POINT(0, 0); u32.ClientToScreen(h, ctypes.byref(pt))


def send(cmd, wait=0.6):
    p.stdin.write((cmd + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(wait)


def screen_of(cx, cy):
    return int(pt.x + G["ox"] + cx * G["scale"]), int(pt.y + G["oy"] + cy * G["scale"])


G = {"ox": 252.0, "oy": 50.0, "scale": 0.878}


before = set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png")))

# ---- 造内容：框 + 框内填充 + 两条直线 + 一个内部空心矩形 ----
send("width 6"); send("color 120 200 250"); send("rect 300 300 700 700", 0.9)
send("color 245 205 90"); send("fill 320 320", 1.4)
send("width 10"); send("color 235 80 90"); send("line"); send("420 430 620 430", 0.9)
send("width 8"); send("color 40 220 130"); send("line"); send("430 560 430 640", 0.9)
send("width 6"); send("color 200 120 240"); send("rect 480 480 620 600", 0.9)
send("save", 1.2)
grab(h, "pixmove_00_before.png")
send("state", 0.5)
log.flush()
txt = open(logp, encoding="utf-8", errors="replace").read()
m = re.findall(r"\[视图\] zoom=([\d.]+) scale=([\d.]+) ox=([\d.]+) oy=([\d.]+)", txt)
if m:
    z, sc, ox, oy = m[-1]
    G["scale"], G["ox"], G["oy"] = float(sc), float(ox), float(oy)
    print("视图: zoom=%s scale=%s ox=%s oy=%s" % (z, sc, ox, oy))
wr = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(wr))
pp = wt.POINT(0, 0); u32.ClientToScreen(h, ctypes.byref(pp))
print("窗口", wr.left, wr.top, wr.right, wr.bottom, "客户区原点", pp.x, pp.y)

# ---- M 拖动：框内 (500,400) 往右拖 60 格 ----
send("move", 0.4)
sx, sy = screen_of(500, 400)
ex, ey = screen_of(560, 400)
u32.SetForegroundWindow(h); time.sleep(0.35)
# 先把窗口点活（点标题栏），否则注入的点击会被挡在前面的窗口吃掉
u32.SetCursorPos(wr.left + 700, wr.top + 12); time.sleep(0.25)
u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.1)
u32.mouse_event(0x0004, 0, 0, 0, 0); time.sleep(0.35)
u32.SetForegroundWindow(h); time.sleep(0.25)
u32.SetCursorPos(sx, sy); time.sleep(0.3)
cur = wt.POINT(0, 0); u32.GetCursorPos(ctypes.byref(cur))
print("按下点 screen", sx, sy, "实际", cur.x, cur.y, " 期望画布 (500,400)")
u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.2)
for i in range(1, 16):
    u32.SetCursorPos(sx + (ex - sx) * i // 15, sy)
    time.sleep(0.04)
time.sleep(0.2)
grab(h, "pixmove_01_dragging.png")
u32.mouse_event(0x0004, 0, 0, 0, 0)
time.sleep(0.5)
grab(h, "pixmove_02_done.png")
send("save", 1.4)


def drag(cx0, cy0, cx1, cy1, tag):
    sx, sy = screen_of(cx0, cy0)
    ex, ey = screen_of(cx1, cy1)
    u32.SetForegroundWindow(h); time.sleep(0.25)
    u32.SetCursorPos(sx, sy); time.sleep(0.25)
    u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.15)
    for i in range(1, 16):
        u32.SetCursorPos(sx + (ex - sx) * i // 15, sy + (ey - sy) * i // 15)
        time.sleep(0.04)
    time.sleep(0.2)
    grab(h, tag + "_dragging.png")
    u32.mouse_event(0x0004, 0, 0, 0, 0); time.sleep(0.5)
    grab(h, tag + "_done.png")


# ---- 再拖一次：故意拖出框外，看裁剪 ----
send("move", 0.3)
drag(500, 400, 760, 400, "pixmove_04_far")
send("save", 1.4)

# ---- 放大 8 倍：像素块必须是硬边方块 ----
send("zoom 8", 0.6)
grab(h, "pixmove_05_zoom8.png")
send("fit", 0.5)

# ---- 撤销：整份还原 ----
send("undo", 1.0)
grab(h, "pixmove_03_undo.png")

send("quit", 0.4)
time.sleep(0.5)
p.kill(); log.close()

new = sorted(set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png"))) - before)
print("新导出:", new)
if len(new) >= 2:
    for tag, f in [("移动前", new[0]), ("移动后", new[1])]:
        im = Image.open(f).convert("RGBA")
        print(tag, os.path.basename(f))
        for name, xy in [("外框左上(300,300)", (300, 300)), ("外框右边(697,450)", (697, 450)),
                         ("左侧应空(330,450)", (330, 450)),
                         ("旧红线(450,430)", (450, 430)), ("新红线(510,430)", (510, 430)),
                         ("旧内框左(479,540)", (479, 540)), ("新内框左(538,540)", (538, 540)),
                         ("框外(200,200)", (200, 200))]:
            print("   ", name, im.getpixel(xy))
print("---- log ----")
print(open(logp, encoding="utf-8", errors="replace").read())

# -*- coding: utf-8 -*-
"""Scanf 三角形：鼠标点 3 下闭合成三角 -> 控制台敲坐标再出一个 -> 共线拒绝 -> 撤销 -> 保存"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt
from PIL import Image, ImageGrab

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
PARTS = r"D:\Evil Luce\x64\Release\OutPut\parts"
OUT = r"D:\Evil Luce\import"
u32 = ctypes.WinDLL("user32")

def find_hwnd(pid):
    found = []
    @ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
    def cb(h, l):
        p = wt.DWORD()
        u32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u32.IsWindowVisible(h):
            found.append(h)
        return True
    u32.EnumWindows(cb, 0)
    return found[0] if found else None

def client_origin(hwnd):
    r = wt.RECT(); u32.GetClientRect(hwnd, ctypes.byref(r))
    pt = wt.POINT(0, 0); u32.ClientToScreen(hwnd, ctypes.byref(pt))
    return pt.x, pt.y, r.right, r.bottom

def click(x, y):
    u32.SetCursorPos(x, y); time.sleep(0.2)
    u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.05)
    u32.mouse_event(0x0004, 0, 0, 0, 0); time.sleep(0.3)

def shot(path, hwnd):
    r = wt.RECT(); u32.GetWindowRect(hwnd, ctypes.byref(r))
    ImageGrab.grab(bbox=(r.left, r.top, r.right, r.bottom)).save(path)

log = open(os.path.join(OUT, "scanf_tri.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdin=subprocess.PIPE)
time.sleep(4)
h = find_hwnd(p.pid)
ox, oy, cw, ch = client_origin(h)
print("hwnd=%s  客户区 (%d,%d) %dx%d" % (h, ox, oy, cw, ch))

def say(line):
    p.stdin.write((line + "\n").encode("utf-8")); p.stdin.flush()
    time.sleep(0.6)

# 1) 鼠标连点三个点 -> 自动成一个三角
for dx, dy in ((0.22, 0.22), (0.52, 0.18), (0.34, 0.52)):
    click(ox + int(cw * dx), oy + int(ch * dy))
time.sleep(0.4)

# 2) 控制台敲三个坐标 -> 第二个三角（右上区域）
say("700 200 940 240 900 460")

# 3) 共线三点 -> 应被拒绝
say("120 700 220 720 320 740")

# 4) 敲两个点，留待定，鼠标悬停看橡皮筋
say("520 700 760 760")
u32.SetCursorPos(ox + int(cw * 0.62), oy + int(ch * 0.90))
time.sleep(0.6)
shot(os.path.join(OUT, "scanf_tri.png"), h)

# 5) 撤销一次（应当撤掉待定点而不是三角）
say("undo")
say("undo")

# 6) 保存
before = set(os.listdir(PARTS)) if os.path.isdir(PARTS) else set()
say("save")
time.sleep(1.0)
p.kill(); log.close()

print("---- 日志 ----")
print(open(os.path.join(OUT, "scanf_tri.log"), encoding="utf-8").read())
new = [f for f in os.listdir(PARTS) if f not in before]
print("新增:", new)
for f in new:
    fp = os.path.join(PARTS, f)
    im = Image.open(fp).convert("RGBA")
    a = im.split()[3]
    nz = sum(1 for v in a.getdata() if v > 0)
    print("  %s %dx%d %d B 不透明像素 %d bbox %s" % (f, im.width, im.height, os.path.getsize(fp), nz, a.getbbox()))
    print("  颜色种类:", len(im.convert("RGB").getcolors(maxcolors=100000)))
    im.save(os.path.join(OUT, "_tmp.png"))

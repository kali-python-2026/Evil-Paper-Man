# -*- coding: utf-8 -*-
"""点三个点 → 点「保存 PNG」按钮 → 截图 + 校验导出的 png"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt
from PIL import Image, ImageGrab

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
PARTS = r"D:\Evil Luce\x64\Release\OutPut\parts"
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
    pt = wt.POINT(0, 0)
    u32.ClientToScreen(hwnd, ctypes.byref(pt))
    return pt.x, pt.y, r.right, r.bottom

def click(x, y):
    u32.SetCursorPos(x, y); time.sleep(0.25)
    u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.05)
    u32.mouse_event(0x0004, 0, 0, 0, 0); time.sleep(0.35)

log = open(r"D:\Evil Luce\import\scanf_save.log", "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log)
time.sleep(4)
h = find_hwnd(p.pid)
print("hwnd:", h)
ox, oy, cw, ch = client_origin(h)
print("客户区原点: (%d,%d)  尺寸 %d x %d" % (ox, oy, cw, ch))

# 画布中心区域点三个点
for dx, dy in ((0.35, 0.30), (0.62, 0.55), (0.45, 0.78)):
    click(ox + int(cw * dx), oy + int(ch * dy))
time.sleep(0.5)

before = set(os.listdir(PARTS)) if os.path.isdir(PARTS) else set()
# 点「保存 PNG」按钮：按钮在顶栏 (16,12) 起，宽约 100
click(ox + 60, oy + 28)
time.sleep(1.2)
ImageGrab.grab().save(r"D:\Evil Luce\import\scanf_save.png")
time.sleep(0.3)
p.kill(); log.close()

print(open(r"D:\Evil Luce\import\scanf_save.log", encoding="utf-8").read())
new = [f for f in os.listdir(PARTS) if f not in before] if os.path.isdir(PARTS) else []
print("新增文件:", new)
for f in new:
    fp = os.path.join(PARTS, f)
    im = Image.open(fp)
    print("  %s  %dx%d  %s  %d B" % (f, im.width, im.height, im.mode, os.path.getsize(fp)))
    a = im.convert("RGBA").split()[3]
    print("  不透明像素:", sum(1 for v in a.getdata() if v > 0))

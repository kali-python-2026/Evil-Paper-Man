# -*- coding: utf-8 -*-
"""画同一个小人，分别在 1x 和滚轮放大到脑袋后截图"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt, math
from PIL import Image, ImageGrab

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
OUT = r"D:\Evil Luce\import"
TOPBAR = 60
u32 = ctypes.WinDLL("user32")
WHEEL = 0x0800


def find_hwnd(pid):
    found = []
    @ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
    def cb(h, l):
        p = wt.DWORD(); u32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u32.IsWindowVisible(h): found.append(h)
        return True
    u32.EnumWindows(cb, 0)
    return found[0] if found else None


def tri(p, q, r): return "%d %d %d %d %d %d" % (p + q + r)


hc = (500, 250); R = 95
hexp = [(round(hc[0] + R * math.cos(math.radians(a))), round(hc[1] + R * math.sin(math.radians(a))))
        for a in range(0, 360, 60)]

seq = ["curve", "8", "width 44", "380 250 385 110 615 110 620 250", "tri", "2"]
for i in range(6):
    seq.append(tri(hc, hexp[i], hexp[(i + 1) % 6]))
seq += ["3", tri((455, 375), (545, 375), (575, 640)), tri((455, 375), (575, 640), (425, 640))]
seq += ["2", tri((457, 385), (412, 585), (466, 580)), tri((543, 385), (588, 585), (534, 580))]
seq += ["4", tri((455, 640), (500, 640), (478, 865)), tri((500, 640), (545, 640), (522, 865))]
seq += ["6", "curve", "width 16", "415 600 500 655 545 555 590 610"]

log = open(os.path.join(OUT, "scanf_zoom2.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdin=subprocess.PIPE)
time.sleep(3.5)
h = find_hwnd(p.pid)

cr = wt.RECT(); u32.GetClientRect(h, ctypes.byref(cr))
pt = wt.POINT(0, 0); u32.ClientToScreen(h, ctypes.byref(pt))
cw, chh = cr.right, cr.bottom
wr = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(wr))
print("客户区 %dx%d 原点 (%d,%d)" % (cw, chh, pt.x, pt.y))

for ln in seq:
    p.stdin.write((ln + "\n").encode()); p.stdin.flush(); time.sleep(0.2)
time.sleep(0.5)

scale0 = min(cw / 1000.0, (chh - TOPBAR) / 1000.0)
ox = (cw - 1000 * scale0) / 2.0
oy = TOPBAR + ((chh - TOPBAR) - 1000 * scale0) / 2.0
print("1x scale=%.4f ox=%.1f oy=%.1f" % (scale0, ox, oy))

def to_screen(x, y):
    return int(pt.x + ox + x * scale0), int(pt.y + oy + y * scale0)


def shot(name, cursor):
    u32.SetCursorPos(*cursor); time.sleep(0.45)
    f = os.path.join(OUT, name)
    ImageGrab.grab(bbox=(wr.left, wr.top, wr.right, wr.bottom)).save(f)
    print("截图", name)
    return f


f1 = shot("zoom_full.png", to_screen(760, 700))      # 光标放空处，别挡人

hx, hy = to_screen(hc[0], hc[1])
u32.SetCursorPos(hx, hy); time.sleep(0.3)
for _ in range(5):
    u32.mouse_event(WHEEL, 0, 0, 120, 0); time.sleep(0.12)
time.sleep(0.6)
f2 = shot("zoom_head.png", (hx, hy))
p.kill(); log.close()

txt = open(os.path.join(OUT, "scanf_zoom2.log"), encoding="utf-8").read()
print("件数:", len([l for l in txt.splitlines() if ("三角 #" in l or "曲线 #" in l)]))

# 拼一张对比图
a = Image.open(f1); b = Image.open(f2)
sc = 0.52
aw = int(a.width * sc); ah = int(a.height * sc)
pair = Image.new("RGB", (aw * 2 + 12, ah), (24, 26, 30))
pair.paste(a.convert("RGB").resize((aw, ah)), (0, 0))
pair.paste(b.convert("RGB").resize((aw, ah)), (aw + 12, 0))
pair.save(os.path.join(OUT, "zoom_pair.png"))
print("对比图 zoom_pair.png", pair.size)

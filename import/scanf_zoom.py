# -*- coding: utf-8 -*-
"""验证 Scanf 的缩放：滚轮 / 中键拖 / 右键拖平移 / 复位。
证据两条：窗口标题里的 zoom 值 + 屏幕上 200 格亮线的像素间距（理论 173.2 * zoom）"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt, statistics
from PIL import Image, ImageGrab

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
PARTS = os.path.join(CP, "OutPut", "parts")
OUT = r"D:\Evil Luce\import"
u32 = ctypes.WinDLL("user32")

WHEEL, MDOWN, MUP, RDOWN, RUP = 0x0800, 0x0020, 0x0040, 0x0008, 0x0010


def find_hwnd(pid):
    found = []
    @ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
    def cb(h, l):
        p = wt.DWORD(); u32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u32.IsWindowVisible(h): found.append(h)
        return True
    u32.EnumWindows(cb, 0)
    return found[0] if found else None


def title(h):
    n = u32.GetWindowTextLengthW(h) + 2
    buf = ctypes.create_unicode_buffer(n)
    u32.GetWindowTextW(h, buf, n)
    t = buf.value
    z = t.split("缩放 ")[-1].split("x")[0] if "缩放" in t else "?"
    return z, t


def measure(png, name):
    im = Image.open(png).convert("RGB")
    w, hh = im.size
    y = int(hh * 0.55)
    xs = []
    for x in range(w):
        r, g, b = im.getpixel((x, y))
        if (r, g, b) == (92, 98, 110):      # 200 格亮线，颜色唯一
            xs.append(x)
    lines = []
    for x in xs:
        if lines and x - lines[-1][-1] <= 2: lines[-1].append(x)
        else: lines.append([x])
    c = [sum(l) / len(l) for l in lines]
    gaps = [round(c[i + 1] - c[i], 1) for i in range(len(c) - 1)]
    est = round(statistics.median(gaps) / 173.205, 2) if gaps else None
    print("%-10s 亮线 %d 条  间距 %s  ->  实测倍率 %s" % (name, len(c), gaps[:6], est))
    return est


log = open(os.path.join(OUT, "scanf_zoom.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdin=subprocess.PIPE)
time.sleep(3.5)
h = find_hwnd(p.pid)
r = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(r))
cw, ch = r.right - r.left, r.bottom - r.top
cx, cy = r.left + cw // 2, r.top + ch // 2
print("窗口 %dx%d" % (cw, ch))

def shot(tag):
    u32.SetCursorPos(cx, cy); time.sleep(0.4)
    f = os.path.join(OUT, "zoom_%s.png" % tag)
    ImageGrab.grab(bbox=(r.left, r.top, r.right, r.bottom)).save(f)
    z, t = title(h)
    print("  标题 zoom=%s" % z)
    return f

z, _ = title(h); print("起始 zoom =", z)
measure(shot("1x"), "1x")

u32.SetCursorPos(cx, cy); time.sleep(0.3)
for _ in range(3):
    u32.mouse_event(WHEEL, 0, 0, 120, 0); time.sleep(0.12)
time.sleep(0.5)
measure(shot("wheel3"), "滚轮+3")

u32.SetCursorPos(cx, cy); time.sleep(0.2)
u32.mouse_event(MDOWN, 0, 0, 0, 0); time.sleep(0.1)
for i in range(1, 11):
    u32.SetCursorPos(cx, cy - i * 12); time.sleep(0.03)
u32.mouse_event(MUP, 0, 0, 0, 0); time.sleep(0.5)
measure(shot("middrag"), "中键上拖")

# 右键拖 150px 平移，只关心画面位置变了没
u32.SetCursorPos(cx, cy); time.sleep(0.2)
u32.mouse_event(RDOWN, 0, 0, 0, 0); time.sleep(0.1)
for i in range(1, 11):
    u32.SetCursorPos(cx + i * 15, cy); time.sleep(0.03)
u32.mouse_event(RUP, 0, 0, 0, 0); time.sleep(0.5)
measure(shot("pan"), "右键拖")

p.stdin.write(b"fit\n"); p.stdin.flush(); time.sleep(0.7)
measure(shot("reset"), "fit 复位")

p.stdin.write(b"zoom 4\n"); p.stdin.flush(); time.sleep(0.7)
measure(shot("zoom4"), "zoom 4")

before = set(os.listdir(PARTS))
p.stdin.write(b"save\n"); p.stdin.flush()
time.sleep(1.4)
p.kill(); log.close()

new = [f for f in os.listdir(PARTS) if f not in before]
if new:
    f = os.path.join(PARTS, sorted(new)[-1])
    im = Image.open(f).convert("RGBA")
    print("导出 %s  %dx%d  %d B" % (os.path.basename(f), im.size[0], im.size[1], os.path.getsize(f)))

txt = open(os.path.join(OUT, "scanf_zoom.log"), encoding="utf-8").read()
print("---- 日志 ----")
print("\n".join([l for l in txt.splitlines() if ("缩放" in l or "视图" in l or "保存" in l)]))

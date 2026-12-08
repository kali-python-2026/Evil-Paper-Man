# -*- coding: utf-8 -*-
"""混用演示：两段贝塞尔当头发、一个六边形三角扇当脑袋、三角拼躯干四肢、一段曲线当腰带"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt, math, collections
from PIL import Image, ImageGrab

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
PARTS = os.path.join(CP, "OutPut", "parts")
OUT = r"D:\Evil Luce\import"
u32 = ctypes.WinDLL("user32")

def find_hwnd(pid):
    found = []
    @ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
    def cb(h, l):
        p = wt.DWORD(); u32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u32.IsWindowVisible(h): found.append(h)
        return True
    u32.EnumWindows(cb, 0)
    return found[0] if found else None

def tri(p, q, r): return "%d %d %d %d %d %d" % (p+q+r)

hc = (500, 250); R = 95
hexp = [(round(hc[0] + R*math.cos(math.radians(a))), round(hc[1] + R*math.sin(math.radians(a))))
        for a in range(0, 360, 60)]

seq = []
seq += ["curve", "8", "width 44"]                          # 黑：头发（先画，压在脑袋后面）
seq += ["380 250 385 110 615 110 620 250"]
seq += ["tri", "2"]                                        # 浅肤：脑袋（三角扇）
for i in range(6):
    seq.append(tri(hc, hexp[i], hexp[(i+1) % 6]))
seq += ["3"]                                               # 红：躯干
seq += [tri((455, 375), (545, 375), (575, 640)), tri((455, 375), (575, 640), (425, 640))]
seq += ["2"]                                               # 手臂
seq += [tri((457, 385), (412, 585), (466, 580)), tri((543, 385), (588, 585), (534, 580))]
seq += ["4"]                                               # 蓝：腿
seq += [tri((455, 640), (500, 640), (478, 865)), tri((500, 640), (545, 640), (522, 865))]
seq += ["6", "curve", "width 16"]                          # 白：腰带（曲线）
seq += ["415 600 500 655 545 555 590 610"]

log = open(os.path.join(OUT, "scanf_mix.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdin=subprocess.PIPE)
time.sleep(3.5)
h = find_hwnd(p.pid)
before = set(os.listdir(PARTS))
for ln in seq:
    p.stdin.write((ln + "\n").encode()); p.stdin.flush(); time.sleep(0.22)
time.sleep(0.5)
u32.SetCursorPos(40, 40); time.sleep(0.4)
r = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(r))
ImageGrab.grab(bbox=(r.left, r.top, r.right, r.bottom)).save(os.path.join(OUT, "scanf_mix.png"))
p.stdin.write(b"save\n"); p.stdin.flush()
time.sleep(1.3)
p.kill(); log.close()

txt = open(os.path.join(OUT, "scanf_mix.log"), encoding="utf-8").read()
print("\n".join([l for l in txt.splitlines() if ("三角 #" in l or "曲线 #" in l or "保存" in l)][-6:]))

new = [f for f in os.listdir(PARTS) if f not in before]
f = os.path.join(PARTS, sorted(new)[-1])
im = Image.open(f).convert("RGBA")
a = im.split()[3]
cnt = collections.Counter(im.getdata())
print(os.path.basename(f), "%dx%d" % im.size, os.path.getsize(f), "B  色数", len(cnt),
      " 不透明", sum(n for c, n in cnt.items() if c[3] > 0), " bbox", a.getbbox())
print("  调色板实际用到的色:", sorted({c for c in cnt if c[3] > 0}))

bg = Image.new("RGBA", im.size, (60, 62, 68, 255))
bg.alpha_composite(im)
bg.convert("RGB").resize((520, 520)).save(os.path.join(OUT, "mix_preview.png"))
print("预览完成")

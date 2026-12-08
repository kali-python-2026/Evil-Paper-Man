# -*- coding: utf-8 -*-
"""演示：用三角形色块拼一个小人（头部六边形扇 + 躯干/四肢），截图 + 导出 + 合成预览"""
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

def tri(p, q, r):
    return "%d %d %d %d %d %d" % (p[0], p[1], q[0], q[1], r[0], r[1])

# 头部：半径 100 的六边形，从圆心扇出 6 个三角
hc = (500, 250); R = 100
hexp = [(round(hc[0] + R*math.cos(math.radians(a))), round(hc[1] + R*math.sin(math.radians(a))))
        for a in range(0, 360, 60)]

seq = []
seq.append("2")                                                   # 浅肤
for i in range(6):
    seq.append(tri(hc, hexp[i], hexp[(i+1) % 6]))
seq.append("3")                                                   # 红：躯干
seq.append(tri((455, 395), (545, 395), (575, 660)))
seq.append(tri((455, 395), (575, 660), (425, 660)))
seq.append("2")                                                   # 手臂
seq.append(tri((457, 405), (412, 605), (466, 600)))
seq.append(tri((543, 405), (588, 605), (534, 600)))
seq.append("4")                                                   # 蓝：腿
seq.append(tri((455, 660), (500, 660), (478, 885)))
seq.append(tri((500, 660), (545, 660), (522, 885)))

log = open(os.path.join(OUT, "scanf_demo.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdin=subprocess.PIPE)
time.sleep(3.5)
h = find_hwnd(p.pid)
before = set(os.listdir(PARTS))
for ln in seq:
    p.stdin.write((ln + "\n").encode()); p.stdin.flush(); time.sleep(0.22)
time.sleep(0.6)

u32.SetCursorPos(40, 40)         # 鼠标挪开，别让十字线挡在脸上
time.sleep(0.4)
r = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(r))
ImageGrab.grab(bbox=(r.left, r.top, r.right, r.bottom)).save(os.path.join(OUT, "scanf_demo.png"))

p.stdin.write(b"save\n"); p.stdin.flush()
time.sleep(1.2)
p.kill(); log.close()

txt = open(os.path.join(OUT, "scanf_demo.log"), encoding="utf-8").read()
print("\n".join([l for l in txt.splitlines() if "三角 #" in l or "保存" in l or "选色" in l][-8:]))

new = [f for f in os.listdir(PARTS) if f not in before]
f = os.path.join(PARTS, sorted(new)[-1])
im = Image.open(f).convert("RGBA")
a = im.split()[3]
cnt = collections.Counter(im.getdata())
print("%s %dx%d %d B  色数 %d  不透明 %d  bbox %s"
      % (os.path.basename(f), im.width, im.height, os.path.getsize(f), len(cnt),
         sum(1 for v in a.getdata() if v > 0), a.getbbox()))
for c, n in cnt.most_common(6):
    print("   ", c, n)

bg = Image.new("RGBA", im.size, (150, 150, 156, 255))
bg.alpha_composite(im)
bg.convert("RGB").resize((520, 520)).save(os.path.join(OUT, "demo_preview.png"))
print("预览:", os.path.join(OUT, "demo_preview.png"))

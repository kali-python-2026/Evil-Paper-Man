# -*- coding: utf-8 -*-
"""平头验证：单条粗直线的 bbox / 面积；四条平头直线拼闭框，量角有没有凸出去或留缺口"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt, collections
from PIL import Image

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
PARTS = os.path.join(CP, "OutPut", "parts")
OUT = r"D:\Evil Luce\import"


def find_hwnd(pid):
    found = []
    @ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
    def cb(h, l):
        p = wt.DWORD(); u32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u32.IsWindowVisible(h): found.append(h)
        return True
    u32.EnumWindows(cb, 0)
    return found[0] if found else None


u32 = ctypes.WinDLL("user32")


def run(seq, tag):
    log = open(os.path.join(OUT, "scanf_%s.log" % tag), "w", encoding="utf-8")
    p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdin=subprocess.PIPE)
    time.sleep(3.5)
    before = set(os.listdir(PARTS))
    for ln in seq:
        p.stdin.write((ln + "\n").encode()); p.stdin.flush(); time.sleep(0.2)
    time.sleep(0.5)
    p.stdin.write(b"save\n"); p.stdin.flush()
    time.sleep(1.4)
    p.kill(); log.close()
    new = [f for f in os.listdir(PARTS) if f not in before]
    return os.path.join(PARTS, sorted(new)[-1]), os.path.join(OUT, "scanf_%s.log" % tag)


def stat(f, tag):
    im = Image.open(f).convert("RGBA")
    a = im.split()[3]
    bb = a.getbbox()
    solid = sum(1 for v in a.get_flattened_data() if v > 0)
    print("%-16s bbox %s  宽 %d 高 %d  不透明 %d" % (tag, bb, bb[2] - bb[0], bb[3] - bb[1], solid))
    return im, bb, solid


# 1) 单条水平宽 20：平头 -> x 300..699, y 290..309, 面积 500*20=10000
f1, _ = run(["line", "width 20", "3", "300 300 700 300"], "butt1")
im1, bb1, n1 = stat(f1, "水平 w=20")

# 2) 四条平头直线拼闭框，中心线 300..700
f2, _ = run(["line", "width 20", "4",
             "300 300 700 300", "700 300 700 700", "700 700 300 700", "300 700 300 300"], "butt2")
im2, bb2, n2 = stat(f2, "闭框 w=20")

# 3) 45° 宽 20：平头，两端应严格止于端点
f3, _ = run(["line", "width 20", "5", "200 800 600 400"], "butt3")
im3, bb3, n3 = stat(f3, "45° w=20")

print()
print("水平线期望: bbox (300,290,700,310)  面积 10000   (圆头会是 (290,290,710,310)，多两个半圆)")
print("闭框期望:   面积 4*8000 - 4 角重叠 400*4 = 30400，bbox (290,290,710,710)")
print("45° 期望:   面积 ≈ 400*sqrt2*20 = 11314（圆头再加 π*10² ≈ 314）")

# 角上放大看
im2.crop((270, 270, 350, 350)).resize((400, 400), Image.NEAREST).save(os.path.join(OUT, "butt_corner.png"))
im3.crop((520, 380, 640, 500)).resize((480, 480), Image.NEAREST).save(os.path.join(OUT, "butt_end.png"))

bg = Image.new("RGBA", im2.size, (60, 62, 68, 255)); bg.alpha_composite(im2)
bg.convert("RGB").resize((520, 520)).save(os.path.join(OUT, "butt_preview.png"))
print("预览完成")

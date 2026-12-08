# -*- coding: utf-8 -*-
"""色板持久化验证：改槽 → 退出写盘 → 重开读回"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt
from PIL import Image, ImageGrab

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
JSON = os.path.join(CP, "OutPut", "palette.json")
OUT = r"D:\Evil Luce\import"
TOPBAR = 60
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


log1 = open(os.path.join(OUT, "scanf_persist1.log"), "w", encoding="utf-8")
before = os.path.exists(JSON)
if before:
    os.remove(JSON)          # 从干净状态开始

# ---- 第一轮：改两个槽然后退出 ----
p = subprocess.Popen([EXE], cwd=CP, stderr=log1, stdin=subprocess.PIPE)
time.sleep(3.0)
for ln in ["color 18 200 190", "slot 20", "color 90 40 160"]:
    p.stdin.write((ln + "\n").encode()); p.stdin.flush(); time.sleep(0.3)
p.stdin.write(b"quit\n"); p.stdin.flush()
p.wait(timeout=10); log1.close()

print("json 存在:", os.path.exists(JSON), " 大小", os.path.getsize(JSON) if os.path.exists(JSON) else 0)
txt = open(os.path.join(OUT, "scanf_persist1.log"), encoding="utf-8").read()
print("---- 第一轮日志 ----")
print("\n".join([l for l in txt.splitlines() if ("颜色" in l or "存色" in l or "读回" in l or "退出" in l)]))

raw = open(JSON, encoding="utf-8").read()
print("---- palette.json 头 4 行 ----")
print("\n".join(raw.splitlines()[:4]))
print("条目数:", raw.count('"slot"'))
print("槽 1 行:", [l.strip() for l in raw.splitlines() if '"slot": 1,' in l])
print("槽 20 行:", [l.strip() for l in raw.splitlines() if '"slot": 20,' in l])

# ---- 第二轮：重开，读回 + 截图取像素 ----
log2 = open(os.path.join(OUT, "scanf_persist2.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log2, stdin=subprocess.PIPE)
time.sleep(3.5)
h = find_hwnd(p.pid)
cr = wt.RECT(); u32.GetClientRect(h, ctypes.byref(cr))
pt = wt.POINT(0, 0); u32.ClientToScreen(h, ctypes.byref(pt))
wr = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(wr))
cw = cr.right
f = os.path.join(OUT, "persist_after.png")
ImageGrab.grab(bbox=(wr.left, wr.top, wr.right, wr.bottom)).save(f)
im = Image.open(f).convert("RGB")
# 客户区原点在窗口截图里的位置（含边框偏移）
ox, oy = pt.x - wr.left, pt.y - wr.top
# 顶栏快选格 swRect[0]：右侧排布，SW=24 SGAP=6 SPAD=16
sw0x = cw - 16 - (8 * 24 + 7 * 6) + 12
sw0y = TOPBAR // 2
print("槽 1 屏上像素:", im.getpixel((ox + sw0x, oy + sw0y)))
p.kill(); log2.close()

txt2 = open(os.path.join(OUT, "scanf_persist2.log"), encoding="utf-8").read()
print("---- 第二轮日志 ----")
print("\n".join([l for l in txt2.splitlines() if ("读回" in l)]))

# -*- coding: utf-8 -*-
"""跑 Scanf，点三下，截图，验证窗口 + 坐标映射。"""
import subprocess, time, os, ctypes
from PIL import ImageGrab

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
OUT = r"D:\Evil Luce\import\scanf_win.png"
u32 = ctypes.WinDLL("user32")

log = open(r"D:\Evil Luce\import\scanf.log", "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=os.path.dirname(EXE), stderr=log)
time.sleep(4)

def click(x, y):
    u32.SetCursorPos(x, y); time.sleep(0.3)
    u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.06)
    u32.mouse_event(0x0004, 0, 0, 0, 0); time.sleep(0.3)

# 三个点：画布 1000x1000 里挑三个位置
for pt in ((700, 260), (1100, 600), (860, 880)):
    click(*pt)
time.sleep(1.0)
ImageGrab.grab().save(OUT)
time.sleep(0.5)
p.kill()
log.close()
print("退出码:", p.returncode)
print(open(r"D:\Evil Luce\import\scanf.log", encoding="utf-8").read())

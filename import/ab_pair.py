"""同一机位 A/B：鼠标中键热切换 NPR，逐个机位拍一对（off/on），无损 PNG。
用法: python ab_pair.py <prefix>
前置: Common.h 已加中键翻转 g_nprHotOn。
"""
import sys, os, time, subprocess, ctypes
from PIL import ImageGrab
import numpy as np

prefix = sys.argv[1] if len(sys.argv) > 1 else "AP"
env = dict(os.environ)
env.pop("LUCE_NPR", None)          # 启动保持默认关，靠中键切换
u = ctypes.windll.user32

def me(f, dx=0, dy=0, d=0):
    u.mouse_event(f, dx, dy, d, 0)

def grab():
    return ImageGrab.grab()

def in_game(im):
    a = np.asarray(im.convert("RGB")).astype(np.int16)
    p = a[930:1000, 900:1100]
    return p[:, :, 1].mean() > 110 and p[:, :, 1].mean() > p[:, :, 0].mean() + 15

def drag(down, up_, dx, dy, steps=14):
    u.SetCursorPos(960, 540); time.sleep(0.2)
    me(down); time.sleep(0.1)
    for i in range(1, steps + 1):
        u.SetCursorPos(960 + int(dx * i / steps), 540 + int(dy * i / steps))
        time.sleep(0.03)
    time.sleep(0.1); me(up_); time.sleep(0.25)
    u.SetCursorPos(960, 540); time.sleep(0.15)

def toggle():
    u.SetCursorPos(700, 900)          # 落在空地，避免点到 HUD 图标
    time.sleep(0.1)
    me(0x0020); time.sleep(0.06); me(0x0040)
    time.sleep(0.5)

def shot(tag):
    time.sleep(0.5)
    im = grab()
    p = rf"D:\Evil Luce\import\{prefix}_{tag}.png"
    im.save(p)
    print("saved", p, flush=True)

def pair(tag):
    shot(tag + "_off")
    toggle()
    shot(tag + "_on")
    toggle()

subprocess.run(["taskkill", "/F", "/IM", "Luce.exe"], capture_output=True)
time.sleep(1.0)
subprocess.Popen([r"D:\Evil Luce\x64\Release\Luce.exe"], cwd=r"D:\Evil Luce\x64\Release", env=env)
time.sleep(float(os.environ.get("MENU_WAIT", "8")))

entered = False
for _ in range(8):
    u.SetCursorPos(258, 174); time.sleep(0.2)
    me(0x0002); me(0x0004)
    time.sleep(3.0)
    if in_game(grab()):
        entered = True
        break
print("entered:", entered, flush=True)
time.sleep(float(os.environ.get("GAME_WAIT", "14")))

pair("0_default")
drag(0x0002, 0x0004, 40, 0);    pair("1_y011")
drag(0x0002, 0x0004, 40, 0);    pair("2_y023")
drag(0x0002, 0x0004, 0, 45);    pair("3_pitchup")
drag(0x0002, 0x0004, 0, -90);   pair("4_pitchdn")
drag(0x0002, 0x0004, 0, 45)                       # 回水平
drag(0x0008, 0x0010, -172, 0)                     # 光移到侧面
pair("5_side")
drag(0x0008, 0x0010, 172, 0)                      # 光复位
pair("6_reset")

subprocess.run(["taskkill", "/F", "/IM", "Luce.exe"], capture_output=True)
print("done", flush=True)

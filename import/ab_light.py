"""光位 A/B：相机不动，只用右键环绕点光源，每个光位拍一对（off/on）。
用法: python ab_light.py <prefix>
"""
import sys, os, time, subprocess, ctypes
from PIL import ImageGrab
import numpy as np

prefix = sys.argv[1] if len(sys.argv) > 1 else "MG"
env = dict(os.environ)
env.pop("LUCE_NPR", None)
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
    u.SetCursorPos(700, 900); time.sleep(0.1)
    me(0x0020); time.sleep(0.06); me(0x0040); time.sleep(0.5)

def shot(tag):
    time.sleep(0.5)
    im = grab(); p = rf"D:\Evil Luce\import\{prefix}_{tag}.png"
    im.save(p); print("saved", p, flush=True)

def pair(tag):
    shot(tag + "_off"); toggle(); shot(tag + "_on"); toggle()

subprocess.run(["taskkill", "/F", "/IM", "Luce.exe"], capture_output=True)
time.sleep(1.0)
subprocess.Popen([r"D:\Evil Luce\x64\Release\Luce.exe"], cwd=r"D:\Evil Luce\x64\Release", env=env)
time.sleep(float(os.environ.get("MENU_WAIT", "8")))
entered = False
for _ in range(8):
    u.SetCursorPos(258, 174); time.sleep(0.2)
    me(0x0002); me(0x0004); time.sleep(3.0)
    if in_game(grab()): entered = True; break
print("entered:", entered, flush=True)
time.sleep(float(os.environ.get("GAME_WAIT", "14")))

pair("0_front")
drag(0x0008, 0x0010, -172, 0); pair("1_side")     # 光在 +X（侧光）
drag(0x0008, 0x0010, -262, 0); pair("2_back")     # 光在角色背后（逆光）
drag(0x0008, 0x0010, 434, 0);  pair("3_reset")

subprocess.run(["taskkill", "/F", "/IM", "Luce.exe"], capture_output=True)
print("done", flush=True)

"""ramp 图集 A/B：相机不动，按光位顺序拍 正面/侧光/逆光（不切换，模式由环境变量决定进程启动）。
用法: python ramp_ab.py <prefix> LUCE_NPR=1 [LUCE_NPR_RAMP=1]
"""
import sys, os, time, subprocess, ctypes
from PIL import ImageGrab
import numpy as np

prefix = sys.argv[1] if len(sys.argv) > 1 else "RP"
env = dict(os.environ)
env.pop("LUCE_NPR", None); env.pop("LUCE_NPR_RAMP", None)
for kv in sys.argv[2:]:
    k, _, v = kv.partition("=")
    env[k] = v
print("env:", {k: v for k, v in env.items() if k.startswith("LUCE_")}, flush=True)
u = ctypes.windll.user32

def me(f, dx=0, dy=0, d=0):
    u.mouse_event(f, dx, dy, d, 0)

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

def shot(tag):
    time.sleep(0.6)
    p = rf"D:\Evil Luce\import\{prefix}_{tag}.png"
    ImageGrab.grab().save(p); print("saved", p, flush=True)

subprocess.run(["taskkill", "/F", "/IM", "Luce.exe"], capture_output=True)
time.sleep(1.0)
subprocess.Popen([r"D:\Evil Luce\x64\Release\Luce.exe"], cwd=r"D:\Evil Luce\x64\Release", env=env)
time.sleep(float(os.environ.get("MENU_WAIT", "8")))
entered = False
for _ in range(8):
    u.SetCursorPos(258, 174); time.sleep(0.2)
    me(0x0002); me(0x0004); time.sleep(3.0)
    if in_game(ImageGrab.grab()): entered = True; break
print("entered:", entered, flush=True)
time.sleep(float(os.environ.get("GAME_WAIT", "14")))

shot("0_front")
drag(0x0008, 0x0010, -172, 0); shot("1_side")
drag(0x0008, 0x0010, -262, 0); shot("2_back")
drag(0x0008, 0x0010, 434, 0);  shot("3_reset")

subprocess.run(["taskkill", "/F", "/IM", "Luce.exe"], capture_output=True)
print("done", flush=True)

"""单帧实拍：进游戏后等到稳定，不动相机拍一张（A/B 用）。
用法: python pd_shot.py <out.png> LUCE_PD=1 LUCE_PD_ANGLE=-16
"""
import sys, os, time, subprocess, ctypes
from PIL import ImageGrab
import numpy as np

out = sys.argv[1]
env = dict(os.environ)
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
# 等过场动画放完（前几次拍到的是特写过场，机位不可控）
time.sleep(float(os.environ.get("GAME_WAIT", "26")))
time.sleep(0.6)
ImageGrab.grab().save(out)
print("saved", out, flush=True)
subprocess.run(["taskkill", "/F", "/IM", "Luce.exe"], capture_output=True)

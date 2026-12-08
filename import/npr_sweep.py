"""动态镜头扫描 v2：小角度环绕（角色始终在框内），背景随转动切换 草 / 树带 / 天空。
用法: python npr_sweep.py <prefix>
环境变量: LUCE_NPR=1 C 档 / =0 硬赛璐璐; MENU_WAIT, GAME_WAIT
"""
import sys, os, time, subprocess, ctypes
from PIL import ImageGrab
import numpy as np

prefix = sys.argv[1] if len(sys.argv) > 1 else "SW"
env = dict(os.environ)
u = ctypes.windll.user32

def me(f, dx=0, dy=0, d=0):
    u.mouse_event(f, dx, dy, d, 0)

def grab():
    return ImageGrab.grab()

def in_game(im):
    a = np.asarray(im.convert("RGB")).astype(np.int16)
    patch = a[930:1000, 900:1100]
    g = patch[:, :, 1].mean(); r = patch[:, :, 0].mean()
    return g > 110 and g > r + 15

def bodycount(im):
    a = np.asarray(im.convert("RGB")).astype(np.int16)[300:700, 880:1160]
    R, G, B = a[:, :, 0], a[:, :, 1], a[:, :, 2]
    grass = (G > R + 12) & (G > B + 20)
    sky = (B > R + 18) & (B > 150)
    return int((~(grass | sky)).sum())

def drag(down, up_, dx, dy, steps=14):
    u.SetCursorPos(960, 540); time.sleep(0.2)
    me(down); time.sleep(0.1)
    for i in range(1, steps + 1):
        u.SetCursorPos(960 + int(dx * i / steps), 540 + int(dy * i / steps))
        time.sleep(0.03)
    time.sleep(0.1); me(up_); time.sleep(0.2)
    u.SetCursorPos(960, 540); time.sleep(0.15)

def shot(tag):
    time.sleep(0.6)
    im = grab()
    p = rf"D:\Evil Luce\import\{prefix}_{tag}.jpg"
    im.save(p, quality=95)
    print("saved", p, "body", bodycount(im))
    return p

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
print("entered:", entered)
time.sleep(float(os.environ.get("GAME_WAIT", "14")))

# 小角度环绕：每次 40px ≈ 11.5°，角色不离开取景，只换背景
shot("0_y000")
drag(0x0002, 0x0004, 40, 0);  shot("1_y011")
drag(0x0002, 0x0004, 40, 0);  shot("2_y023")
drag(0x0002, 0x0004, 40, 0);  shot("3_y034")
drag(0x0002, 0x0004, -120, 0); shot("4_y000_r")   # 回到原位，验证可重复
drag(0x0002, 0x0004, 0, 45);  shot("5_pitchup")   # 抬头，天空进背景
drag(0x0002, 0x0004, 0, -45); shot("6_pitchdn")   # 低头，近地面草

subprocess.run(["taskkill", "/F", "/IM", "Luce.exe"], capture_output=True)
print("done")

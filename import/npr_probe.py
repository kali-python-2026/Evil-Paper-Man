import sys, os, time, subprocess, ctypes
from PIL import ImageGrab
import numpy as np

plan = sys.argv[1]      # "light" | "cam" | "probe"
prefix = sys.argv[2]
env = dict(os.environ)
u = ctypes.windll.user32

def me(f, dx=0, dy=0, d=0):
    u.mouse_event(f, dx, dy, d, 0)

def grab():
    return ImageGrab.grab()

def char_box(im):
    """粉发掩码粗定位：R 明显高于 G/B"""
    a = np.asarray(im.convert("RGB")).astype(np.int16)
    m = (a[:, :, 0] > 150) & (a[:, :, 0] - a[:, :, 1] > 25) & (a[:, :, 2] > 90) & (a[:, :, 2] < a[:, :, 0])
    m[:300, :900] = False          # 排除 HUD
    ys, xs = np.where(m)
    if len(xs) < 200:
        return None
    return (xs.min(), ys.min(), xs.max(), ys.max(), len(xs))

def in_game(im):
    a = np.asarray(im.convert("RGB")).astype(np.int16)
    patch = a[930:1000, 900:1100]
    g = patch[:, :, 1].mean(); r = patch[:, :, 0].mean()
    return g > 110 and g > r + 15

def drag(down, up_, dx, dy, steps=14):
    u.SetCursorPos(960, 540); time.sleep(0.2)
    me(down); time.sleep(0.1)
    for i in range(1, steps + 1):
        u.SetCursorPos(960 + int(dx * i / steps), 540 + int(dy * i / steps))
        time.sleep(0.03)
    time.sleep(0.1); me(up_); time.sleep(0.2)
    u.SetCursorPos(960, 540); time.sleep(0.15)

def wheel(n):
    for _ in range(abs(n)):
        me(0x0800, 0, 0, 120 if n > 0 else -120); time.sleep(0.12)

def shot(tag):
    time.sleep(0.7)
    im = grab()
    p = rf"D:\Evil Luce\import\{prefix}_{tag}.jpg"
    im.save(p, quality=95)
    b = char_box(im)
    print("saved", p, im.size, "charbox", b)
    return im

subprocess.run(["taskkill", "/F", "/IM", "Luce.exe"], capture_output=True)
time.sleep(1.0)
subprocess.Popen([r"D:\Evil Luce\x64\Release\Luce.exe"], cwd=r"D:\Evil Luce\x64\Release", env=env)
time.sleep(float(os.environ.get("MENU_WAIT", "6")))

# 反复点「开始」直到真的进入游戏（菜单动画会换帧，按钮不一定在）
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

if plan == "probe":
    shot("probe")
elif plan == "zoom":
    shot("z0")
    for n in (2, 2, 2):
        wheel(n)
        time.sleep(0.4)
        shot(f"z{n}")
elif plan == "light":
    # 先把角色走近镜头：W 按住 3s（MODEL_MOVE_SPEED 0.9 → 约 2.7 单位）
    subprocess.run([os.environ.get("PYEXE", sys.executable), r"D:\Evil Luce\import\key_hold.py", "0x57", "0x11", "3.0"],
                   capture_output=True)
    time.sleep(0.8)
    shot("0_front")
    drag(0x0008, 0x0010, -172, 0)     # yaw 2.606 → 1.571：光在 +X = 侧光
    shot("1_side")
    drag(0x0008, 0x0010, -262, 0)     # yaw → 0：光在角色背后 = 逆光
    shot("2_back")
    drag(0x0008, 0x0010, 434, 0)      # 复原
    shot("3_reset")
elif plan == "cam":
    shot("0_default")
    drag(0x0002, 0x0004, 0, -35)
    shot("1_pitchup")
    drag(0x0002, 0x0004, 0, 70)
    shot("2_pitchdown")
    drag(0x0002, 0x0004, 0, -35)
    wheel(2)
    shot("3_near")

subprocess.run(["taskkill", "/F", "/IM", "Luce.exe"], capture_output=True)

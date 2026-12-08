import sys, os, time, subprocess, ctypes
from PIL import ImageGrab

plan = sys.argv[1]      # "light" | "cam"
prefix = sys.argv[2]
env = dict(os.environ)
u = ctypes.windll.user32

def me(f, dx=0, dy=0, d=0):
    u.mouse_event(f, dx, dy, d, 0)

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
        me(0x0800, 0, 0, 120 if n > 0 else -120); time.sleep(0.1)

def shot(tag):
    time.sleep(0.7)
    im = ImageGrab.grab()
    p = rf"D:\Evil Luce\import\{prefix}_{tag}.jpg"
    im.save(p, quality=95)
    print("saved", p, im.size)

subprocess.run(["taskkill", "/F", "/IM", "Luce.exe"], capture_output=True)
time.sleep(1.0)
subprocess.Popen([r"D:\Evil Luce\x64\Release\Luce.exe"], cwd=r"D:\Evil Luce\x64\Release", env=env)
time.sleep(float(os.environ.get("MENU_WAIT", "5")))
u.SetCursorPos(258, 174); time.sleep(0.25)
me(0x0002); me(0x0004)
time.sleep(float(os.environ.get("GAME_WAIT", "10")))

# LIGHT_SPEED = 0.006 rad/px → 1° ≈ 2.91px
if plan == "light":
    shot("0_front")
    drag(0x0008, 0x0010, -172, 0)     # yaw 2.606 → 1.571：光在 +X = 侧光
    shot("1_side")
    drag(0x0008, 0x0010, -262, 0)     # yaw → 0：光在角色背后 = 逆光
    shot("2_back")
    drag(0x0008, 0x0010, 434, 0)      # 复原
    shot("3_reset")
elif plan == "cam":
    shot("0_default")
    drag(0x0002, 0x0004, 0, -35)      # 抬头 ~10°
    shot("1_pitchup")
    drag(0x0002, 0x0004, 0, 70)       # 低头 ~10°
    shot("2_pitchdown")
    drag(0x0002, 0x0004, 0, -35)      # 回正
    wheel(2)                           # 前进 2.4 单位
    shot("3_near")

subprocess.run(["taskkill", "/F", "/IM", "Luce.exe"], capture_output=True)

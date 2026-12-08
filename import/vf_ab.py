import sys, os, time, subprocess, ctypes
from ctypes import wintypes
out = sys.argv[1]
env = dict(os.environ)
for k in ("LUCE_VOLFOG","LUCE_VF_DENS","LUCE_VF_SUN","LUCE_VF_HEIGHT"):
    env.pop(k, None)
vf = os.environ.get("VF","")
if vf: env["LUCE_VOLFOG"] = vf
for k in ("LUCE_VF_DENS","LUCE_VF_SUN","LUCE_VF_HEIGHT"):
    v = os.environ.get(k)
    if v: env[k] = v
subprocess.run(["taskkill","/F","/IM","Luce.exe"], capture_output=True)
time.sleep(1.0)
subprocess.Popen([r"D:\Evil Luce\x64\Release\Luce.exe"], cwd=r"D:\Evil Luce\x64\Release", env=env)
u = ctypes.windll.user32
time.sleep(float(os.environ.get("MENU_WAIT","5")))
u.SetCursorPos(258, 174)
time.sleep(0.25)
u.mouse_event(0x0002,0,0,0,0); u.mouse_event(0x0004,0,0,0,0)   # down+up
time.sleep(float(os.environ.get("GAME_WAIT","10")))
from PIL import ImageGrab
im = ImageGrab.grab(); im.save(out, quality=95)
print("saved", out, im.size)
subprocess.run(["taskkill","/F","/IM","Luce.exe"], capture_output=True)

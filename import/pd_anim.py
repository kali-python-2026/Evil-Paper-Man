import sys, os, time, subprocess, ctypes
from PIL import ImageGrab
import numpy as np
prefix="PDA"; N=16; STEP=0.062
env=dict(os.environ)
for kv in sys.argv[1:]:
    k,_,v=kv.partition("="); env[k]=v
print("env:",{k:v for k,v in env.items() if k.startswith("LUCE_")},flush=True)
u=ctypes.windll.user32
def me(f,dx=0,dy=0,d=0): u.mouse_event(f,dx,dy,d,0)
def in_game(im):
    a=np.asarray(im.convert("RGB")).astype(np.int16); p=a[930:1000,900:1100]
    return p[:,:,1].mean()>110 and p[:,:,1].mean()>p[:,:,0].mean()+15
subprocess.run(["taskkill","/F","/IM","Luce.exe"],capture_output=True); time.sleep(1.0)
subprocess.Popen([r"D:\Evil Luce\x64\Release\Luce.exe"],cwd=r"D:\Evil Luce\x64\Release",env=env)
time.sleep(8)
ok=False
for _ in range(8):
    u.SetCursorPos(258,174); time.sleep(0.2); me(0x0002); me(0x0004); time.sleep(3.0)
    if in_game(ImageGrab.grab()): ok=True; break
print("entered:",ok,flush=True); time.sleep(14)
box=(690,320,900,680)
fr=[]
t0=time.time()
for i in range(N):
    tgt=t0+i*STEP
    while time.time()<tgt: time.sleep(0.004)
    fr.append(ImageGrab.grab().crop(box))
print("captured",len(fr),flush=True)
subprocess.run(["taskkill","/F","/IM","Luce.exe"],capture_output=True)
fr=[f.resize((f.width*2,f.height*2),1) for f in fr]
fr[0].save(r"D:\Evil Luce\import\PD_engine_anim.gif",save_all=True,append_images=fr[1:],duration=62,loop=0)
print("gif ok",flush=True)

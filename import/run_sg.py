# -*- coding: utf-8 -*-
"""跑 Start_Game.exe，进游戏抓图，确认这条入口和 Luce.exe 一样能用。"""
import subprocess, time, os, threading, ctypes
from PIL import ImageGrab

EXE = r"D:\Evil Luce\x64\Release"
OUT = r"D:\Evil Luce\import"
log = open(os.path.join(OUT, "run_sg.log"), "wb")
p = subprocess.Popen([os.path.join(EXE, "Start_Game.exe")], cwd=EXE,
                     stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
threading.Thread(target=lambda: [log.write(l) or log.flush() for l in p.stdout], daemon=True).start()

u32 = ctypes.WinDLL("user32")
def click(x, y):
    u32.SetCursorPos(x, y); time.sleep(0.15)
    u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.05)
    u32.mouse_event(0x0004, 0, 0, 0, 0)

time.sleep(15)
click(258, 174); time.sleep(0.4); click(258, 174)
time.sleep(14)
ImageGrab.grab().save(os.path.join(OUT, "SG_game.png"))
time.sleep(1)
p.kill(); time.sleep(0.5); log.close()
txt = open(os.path.join(OUT, "run_sg.log"), "rb").read().decode("utf-8", "replace")
print("日志行数:", len(txt.splitlines()))
print("ERROR 行:", [l for l in txt.splitlines() if "error" in l.lower() or "失败" in l])

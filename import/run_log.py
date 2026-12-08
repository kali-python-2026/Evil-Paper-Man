# -*- coding: utf-8 -*-
"""在新树里跑一次，把 SDL_Log 全抓下来，并抓一张进游戏后的截图。"""
import subprocess, time, os, sys, threading
from PIL import ImageGrab

EXE = r"D:\Evil Luce\x64\Release"
OUT = r"D:\Evil Luce\import"
log = open(os.path.join(OUT, "run_new.log"), "wb")
p = subprocess.Popen([os.path.join(EXE, "Luce.exe")], cwd=EXE,
                     stdout=subprocess.PIPE, stderr=subprocess.STDOUT)

def pump():
    for line in p.stdout:
        log.write(line); log.flush()

threading.Thread(target=pump, daemon=True).start()
time.sleep(15)
import ctypes
u32 = ctypes.WinDLL("user32")
u32.SetCursorPos(258, 174); time.sleep(0.15)
u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.05)
u32.mouse_event(0x0004, 0, 0, 0, 0)
time.sleep(14)
ImageGrab.grab().save(os.path.join(OUT, "N_game.png"))
time.sleep(1)
p.kill()
time.sleep(0.5)
log.close()
txt = open(os.path.join(OUT, "run_new.log"), "rb").read().decode("utf-8", "replace")
bad = [l for l in txt.splitlines() if ("not found" in l or "找不到" in l or "失败" in l)]
print("日志行数:", len(txt.splitlines()))
print("异常行:", bad if bad else "无")


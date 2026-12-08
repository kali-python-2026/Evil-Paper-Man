# -*- coding: utf-8 -*-
"""主菜单内存实测：菜单期 / 进游戏后 的 WS、Private，并抓帧确认菜单在动。"""
import ctypes, ctypes.wintypes as wt, subprocess, time, os, sys
from PIL import ImageGrab
import numpy as np

EXE = r"D:\Evil Luce\x64\Release"
proc = subprocess.Popen([os.path.join(EXE, "Luce.exe")], cwd=EXE)

class PMC(ctypes.Structure):
    _fields_ = [("cb", wt.DWORD), ("PageFaultCount", wt.DWORD),
                ("PeakWorkingSetSize", ctypes.c_size_t), ("WorkingSetSize", ctypes.c_size_t),
                ("QuotaPeakPagedPoolUsage", ctypes.c_size_t), ("QuotaPagedPoolUsage", ctypes.c_size_t),
                ("QuotaPeakNonPagedPoolUsage", ctypes.c_size_t), ("QuotaNonPagedPoolUsage", ctypes.c_size_t),
                ("PagefileUsage", ctypes.c_size_t), ("PeakPagefileUsage", ctypes.c_size_t),
                ("PrivateUsage", ctypes.c_size_t)]

psapi = ctypes.WinDLL("psapi")
k32 = ctypes.WinDLL("kernel32")
u32 = ctypes.WinDLL("user32")

def mem(pid):
    h = k32.OpenProcess(0x0400 | 0x0010, False, pid)
    if not h:
        return None
    c = PMC(); c.cb = ctypes.sizeof(PMC)
    ok = psapi.GetProcessMemoryInfo(h, ctypes.byref(c), c.cb)
    k32.CloseHandle(h)
    if not ok:
        return None
    return c.WorkingSetSize / 1048576.0, c.PrivateUsage / 1048576.0

def click(x, y):
    u32.SetCursorPos(x, y)
    time.sleep(0.15)
    u32.mouse_event(0x0002, 0, 0, 0, 0)
    time.sleep(0.05)
    u32.mouse_event(0x0004, 0, 0, 0, 0)

def shot(name):
    img = ImageGrab.grab()
    img.save(os.path.join(r"D:\Evil Luce\import", name))
    return np.asarray(img.convert("RGB"), dtype=np.int16)

rows = []
t0 = time.time()
def sample(tag):
    m = mem(proc.pid)
    el = time.time() - t0
    rows.append((tag, el, m))
    print("t=%5.1fs  %-10s  WS=%7.1f MB  Private=%7.1f MB" % (el, tag, m[0], m[1]), flush=True)

time.sleep(3);   sample("menu+3s")
time.sleep(3);   sample("menu+6s")

a = shot("R_menu_a.png"); time.sleep(0.45); b = shot("R_menu_b.png")
d = np.abs(a - b).mean()
print("菜单两帧差 mean=%.3f（>0.5 说明在播，不是在放同一张）" % d, flush=True)

time.sleep(4);   sample("menu+10s")
time.sleep(6);   sample("menu+16s")

click(258, 174)                 # 进游戏
time.sleep(2.2); sample("game+2s")
time.sleep(4);   sample("game+6s")
time.sleep(8);   sample("game+14s")
shot("R_game.png")

proc.kill()

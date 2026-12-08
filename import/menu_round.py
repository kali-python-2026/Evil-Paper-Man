# -*- coding: utf-8 -*-
"""往返实测：菜单 → 游戏（释放）→ ESC 回菜单（恢复）→ 再确认菜单在动。"""
import ctypes, ctypes.wintypes as wt, subprocess, time, os
from PIL import ImageGrab
import numpy as np

EXE = r"D:\Evil Luce\x64\Release"
proc = subprocess.Popen([os.path.join(EXE, "Luce.exe")], cwd=EXE)
u32 = ctypes.WinDLL("user32"); k32 = ctypes.WinDLL("kernel32"); psapi = ctypes.WinDLL("psapi")

class PMC(ctypes.Structure):
    _fields_ = [("cb", wt.DWORD), ("PageFaultCount", wt.DWORD),
                ("PeakWorkingSetSize", ctypes.c_size_t), ("WorkingSetSize", ctypes.c_size_t),
                ("QuotaPeakPagedPoolUsage", ctypes.c_size_t), ("QuotaPagedPoolUsage", ctypes.c_size_t),
                ("QuotaPeakNonPagedPoolUsage", ctypes.c_size_t), ("QuotaNonPagedPoolUsage", ctypes.c_size_t),
                ("PagefileUsage", ctypes.c_size_t), ("PeakPagefileUsage", ctypes.c_size_t),
                ("PrivateUsage", ctypes.c_size_t)]

def mem():
    h = k32.OpenProcess(0x0400 | 0x0010, False, proc.pid)
    c = PMC(); c.cb = ctypes.sizeof(PMC)
    psapi.GetProcessMemoryInfo(h, ctypes.byref(c), c.cb)
    k32.CloseHandle(h)
    return c.WorkingSetSize / 1048576.0, c.PrivateUsage / 1048576.0

def click(x, y):
    u32.SetCursorPos(x, y); time.sleep(0.12)
    u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.05)
    u32.mouse_event(0x0004, 0, 0, 0, 0)

def key(vk):
    u32.keybd_event(vk, 0, 0, 0); time.sleep(0.05)
    u32.keybd_event(vk, 0, 2, 0)

def grab():
    return np.asarray(ImageGrab.grab().convert("RGB"), dtype=np.int16)

def in_game(a):
    return a[930:1000, 900:1100, 1].mean() > a[930:1000, 900:1100, 0].mean()

time.sleep(6)
print("A 菜单(6s)      WS=%6.1f  Private=%6.1f" % mem(), flush=True)

click(258, 174)                      # 进游戏
time.sleep(8)
ga = grab()
print("B 游戏(8s)      WS=%6.1f  Private=%6.1f   in_game=%s" % (*mem(), in_game(ga)), flush=True)

key(0x1B)                            # ESC 回主菜单
time.sleep(2.5)
m1 = grab(); time.sleep(0.45); m2 = grab()
d = np.abs(m1 - m2).mean()
print("C 回菜单(2.5s)  WS=%6.1f  Private=%6.1f   in_game=%s  两帧差=%.2f"
      % (*mem(), in_game(m1), d), flush=True)

time.sleep(5)
print("D 菜单(7.5s)    WS=%6.1f  Private=%6.1f" % mem(), flush=True)

ImageGrab.grab().save(r"D:\Evil Luce\import\R_back.png")
proc.kill()

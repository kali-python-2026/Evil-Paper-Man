# -*- coding: utf-8 -*-
"""进游戏 → ESC → 抓图（用来定位"返回主菜单"按钮）。"""
import ctypes, ctypes.wintypes as wt, subprocess, time, os
from PIL import ImageGrab

EXE = r"D:\Evil Luce\x64\Release"
proc = subprocess.Popen([os.path.join(EXE, "Luce.exe")], cwd=EXE)
u32 = ctypes.WinDLL("user32")
k32 = ctypes.WinDLL("kernel32")
psapi = ctypes.WinDLL("psapi")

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

print("menu WS=%.1f Private=%.1f" % mem(), flush=True)
time.sleep(5)
click(258, 174)
time.sleep(9)
print("game WS=%.1f Private=%.1f" % mem(), flush=True)
key(0x1B)          # ESC
time.sleep(1.5)
ImageGrab.grab().save(r"D:\Evil Luce\import\R_esc.png")
print("esc shot saved", flush=True)
time.sleep(1)
proc.kill()

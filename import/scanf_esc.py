# -*- coding: utf-8 -*-
"""ESC 语义验证：开板时第一次 ESC 只关板，第二次才退出"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt
from PIL import Image, ImageGrab

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
OUT = r"D:\Evil Luce\import"
u32 = ctypes.WinDLL("user32")
VK_P, VK_ESC = 0x50, 0x1B


def find_hwnd(pid):
    found = []
    @ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
    def cb(h, l):
        p = wt.DWORD(); u32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u32.IsWindowVisible(h): found.append(h)
        return True
    u32.EnumWindows(cb, 0)
    return found[0] if found else None


def key(vk):
    u32.keybd_event(vk, 0, 0, 0); time.sleep(0.06)
    u32.keybd_event(vk, 0, 2, 0); time.sleep(0.5)


log = open(os.path.join(OUT, "scanf_esc.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdin=subprocess.PIPE)
time.sleep(3.5)
h = find_hwnd(p.pid)
u32.SetForegroundWindow(h); time.sleep(0.4)
wr = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(wr))

key(VK_P)
print("开板后还活着:", p.poll() is None)
key(VK_ESC)
alive1 = p.poll() is None
ImageGrab.grab(bbox=(wr.left, wr.top, wr.right, wr.top + 400)).save(os.path.join(OUT, "pal_esc.png"))
key(VK_ESC)
time.sleep(0.8)
alive2 = p.poll() is None
print("第一次 ESC 后还活着:", alive1, " 第二次 ESC 后还活着:", alive2)
try:
    p.wait(timeout=3)
except Exception:
    p.kill()
log.close()
txt = open(os.path.join(OUT, "scanf_esc.log"), encoding="utf-8").read()
print("---- 日志 ----")
print("\n".join([l for l in txt.splitlines() if ("色板" in l or "退出" in l)]))

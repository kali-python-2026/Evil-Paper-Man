import ctypes
import subprocess
import sys
import time
from ctypes import wintypes

user32 = ctypes.windll.user32
WM_KEYDOWN = 0x0100
WM_KEYUP = 0x0101


def find_window():
    pid = None
    for p in subprocess.check_output(['tasklist', '/FI', 'IMAGENAME eq Luce.exe']).decode('gbk', 'ignore').splitlines():
        if 'Luce.exe' in p:
            pid = int(p.split()[1])
            break
    if pid is None:
        raise SystemExit('Luce not running')

    res = []
    EnumProc = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)

    def cb(hwnd, lp):
        q = wintypes.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(q))
        if q.value == pid and user32.IsWindowVisible(hwnd):
            r = wintypes.RECT()
            user32.GetWindowRect(hwnd, ctypes.byref(r))
            if r.right - r.left > 200:
                res.append(hwnd)
        return True

    user32.EnumWindows(EnumProc(cb), 0)
    return res[0]


hwnd = find_window()
vk = int(sys.argv[1], 0)
scan = int(sys.argv[2], 0)
hold = float(sys.argv[3]) if len(sys.argv) > 3 else 1.0

user32.SetForegroundWindow(hwnd)
time.sleep(0.3)

down = (scan << 16) | 0x0001
up = 0xC0000001 | (scan << 16)
user32.PostMessageW(hwnd, WM_KEYDOWN, vk, down)
time.sleep(hold)
user32.PostMessageW(hwnd, WM_KEYUP, vk, up)
print('key post vk=%d scan=%d hold=%.2fs' % (vk, scan, hold))

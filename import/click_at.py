import ctypes, sys, time, subprocess
from ctypes import wintypes

# 用法: python click_at.py <clientX> <clientY>
cx = int(sys.argv[1]); cy = int(sys.argv[2])

user32 = ctypes.windll.user32

pid = None
for p in subprocess.check_output(['tasklist', '/FI', 'IMAGENAME eq Luce.exe']).decode('gbk', 'ignore').splitlines():
    if 'Luce.exe' in p:
        pid = int(p.split()[1]); break
if pid is None:
    print('no Luce process'); sys.exit(1)

res = []
EnumProc = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
def cb(hwnd, lp):
    p = wintypes.DWORD()
    user32.GetWindowThreadProcessId(hwnd, ctypes.byref(p))
    if p.value == pid and user32.IsWindowVisible(hwnd):
        r = wintypes.RECT()
        user32.GetWindowRect(hwnd, ctypes.byref(r))
        if r.right - r.left > 200:
            res.append(hwnd)
    return True
user32.EnumWindows(EnumProc(cb), 0)
hwnd = res[0]

user32.ShowWindow(hwnd, 5)
user32.SetForegroundWindow(hwnd)
time.sleep(0.3)

pt = wintypes.POINT(cx, cy)
user32.ClientToScreen(hwnd, ctypes.byref(pt))
user32.SetCursorPos(pt.x, pt.y)
time.sleep(0.05)
user32.mouse_event(0x0002, 0, 0, 0, 0)   # left down
time.sleep(0.06)
user32.mouse_event(0x0004, 0, 0, 0, 0)   # left up
print('clicked client', cx, cy, '-> screen', pt.x, pt.y)

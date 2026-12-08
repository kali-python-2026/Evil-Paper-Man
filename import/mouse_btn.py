import ctypes, sys, time, subprocess
from ctypes import wintypes

user32 = ctypes.windll.user32
WM_MOUSEMOVE = 0x0200
WM_LBUTTONDOWN = 0x0201
WM_LBUTTONUP = 0x0202


def find_window():
    pid = None
    for p in subprocess.check_output(['tasklist', '/FI', 'IMAGENAME eq Luce.exe']).decode('gbk', 'ignore').splitlines():
        if 'Luce.exe' in p:
            pid = int(p.split()[1]); break
    if pid is None:
        raise SystemExit('Luce 未运行')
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
rect = wintypes.RECT()
user32.GetClientRect(hwnd, ctypes.byref(rect))
print('client', rect.right, rect.bottom)

x, y = int(sys.argv[1]), int(sys.argv[2])
do_click = len(sys.argv) > 3 and sys.argv[3] == 'click'

user32.SetForegroundWindow(hwnd)
time.sleep(0.3)
user32.PostMessageW(hwnd, WM_MOUSEMOVE, 0, (y << 16) | (x & 0xFFFF))
time.sleep(0.15)
time.sleep(0.3)
user32.PostMessageW(hwnd, WM_MOUSEMOVE, 0, (y << 16) | (x & 0xFFFF))

if do_click:
    user32.PostMessageW(hwnd, WM_LBUTTONDOWN, 1, (y << 16) | (x & 0xFFFF))
    time.sleep(0.1)
    user32.PostMessageW(hwnd, WM_LBUTTONUP, 0, (y << 16) | (x & 0xFFFF))
print('done', x, y, 'click' if do_click else 'hover')

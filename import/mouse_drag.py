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


def lparam(x, y):
    return (int(y) << 16) | (int(x) & 0xFFFF)


hwnd = find_window()
x1, y1, x2, y2 = (int(v) for v in sys.argv[1:5])

user32.SetForegroundWindow(hwnd)
time.sleep(0.3)

user32.PostMessageW(hwnd, WM_MOUSEMOVE, 0, lparam(x1, y1))
time.sleep(0.15)
user32.PostMessageW(hwnd, WM_LBUTTONDOWN, 1, lparam(x1, y1))
time.sleep(0.15)

steps = 12
for i in range(1, steps + 1):
    x = x1 + (x2 - x1) * i // steps
    y = y1 + (y2 - y1) * i // steps
    user32.PostMessageW(hwnd, WM_MOUSEMOVE, 1, lparam(x, y))
    time.sleep(0.05)

time.sleep(0.15)
user32.PostMessageW(hwnd, WM_LBUTTONUP, 0, lparam(x2, y2))
print('drag', x1, y1, '->', x2, y2)

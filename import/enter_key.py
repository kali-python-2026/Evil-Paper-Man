import ctypes, time, subprocess
from ctypes import wintypes

user32 = ctypes.windll.user32
WM_KEYDOWN, WM_KEYUP = 0x0100, 0x0101
VK_RETURN, SC_ENTER = 0x0D, 0x1C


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
        p = wintypes.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(p))
        if p.value == pid and user32.IsWindowVisible(hwnd):
            r = wintypes.RECT()
            user32.GetWindowRect(hwnd, ctypes.byref(r))
            if r.right - r.left > 200:
                res.append(hwnd)
        return True
    user32.EnumWindows(EnumProc(cb), 0)
    return res[0]


hwnd = find_window()
print('hwnd', hwnd)
# 先把窗口抬到前台，避免 SDL 因为键盘不在焦点而丢键
user32.ShowWindow(hwnd, 5)
ok = user32.SetForegroundWindow(hwnd)
print('foreground', ok)
time.sleep(0.6)

lp_down = (SC_ENTER << 8) | 0x00000001
lp_up = (SC_ENTER << 8) | 0xC0000001
user32.PostMessageW(hwnd, WM_KEYDOWN, VK_RETURN, lp_down)
time.sleep(0.05)
user32.PostMessageW(hwnd, WM_KEYUP, VK_RETURN, lp_up)
print('enter posted')

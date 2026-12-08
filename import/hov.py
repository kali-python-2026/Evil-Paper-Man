import ctypes, time, subprocess, sys
from ctypes import wintypes
u = ctypes.windll.user32
u.SetProcessDPIAware()
found = []
EnumProc = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
def cb(h, l):
    n = u.GetWindowTextLengthW(h)
    if n:
        buf = ctypes.create_unicode_buffer(n+1)
        u.GetWindowTextW(h, buf, n+1)
        if buf.value.startswith("Evil Luce") and u.IsWindowVisible(h):
            found.append((h, buf.value))
    return True
u.EnumWindows(EnumProc(cb), 0)
print("windows", found[:3])
if not found: sys.exit(1)
hwnd = found[0][0]
class RECT(ctypes.Structure):
    _fields_ = [("l",ctypes.c_long),("t",ctypes.c_long),("r",ctypes.c_long),("b",ctypes.c_long)]
rc = RECT(); u.GetClientRect(hwnd, ctypes.byref(rc))
p = wintypes.POINT(0,0); u.ClientToScreen(hwnd, ctypes.byref(p))
print("client", rc.r, rc.b, "origin", p.x, p.y)
side = min(rc.r/10.0, rc.b/6.0)*0.74
cx = int(p.x + rc.r/10.0 + side/2); cy = int(p.y + rc.b/10.0 + side/2)
print("move", cx, cy, "side", round(side,1))
u.SetCursorPos(cx, cy)
time.sleep(1.5)
subprocess.run([sys.executable, r"D:\Evil Luce\import\shot.py", r"D:\Evil Luce\import\menu_hover.jpg"])

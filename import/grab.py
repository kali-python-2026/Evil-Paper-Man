import ctypes, time
from ctypes import wintypes
from PIL import ImageGrab
u=ctypes.windll.user32; u.SetProcessDPIAware()
h=None
EnumProc=ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
def cb(w,l):
    global h
    if u.IsWindowVisible(w) and u.GetWindowTextLengthW(w):
        b=ctypes.create_unicode_buffer(256); u.GetWindowTextW(w,b,256)
        if "LastBreath" in b.value: h=w
    return True
u.EnumWindows(EnumProc(cb),0)
print("hwnd",h)
if h:
    u.SetForegroundWindow(h); time.sleep(1)
img = ImageGrab.grab()
img.save(r"D:\Evil Luce\import\lb_screen.jpg", quality=90)
print("saved", img.size)

import ctypes, sys, time
from ctypes import wintypes

u32 = ctypes.WinDLL("user32", use_last_error=True)
vk = int(sys.argv[1], 0); scan = int(sys.argv[2], 0)

hwnd = None
def cb(h, _):
    global hwnd
    buf = ctypes.create_unicode_buffer(256)
    u32.GetWindowTextW(h, buf, 256)
    if buf.value.startswith("Evil Luce"):
        hwnd = h; return False
    return True
u32.EnumWindows(ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)(cb), 0)
assert hwnd

lp_down = 1 | (scan << 16)
lp_up = 0xC0000001 | (scan << 16)
u32.PostMessageW(hwnd, 0x0100, vk, lp_down)   # WM_KEYDOWN
time.sleep(0.05)
u32.PostMessageW(hwnd, 0x0101, vk, lp_up)     # WM_KEYUP
print("posted vk", vk, "to", hwnd)

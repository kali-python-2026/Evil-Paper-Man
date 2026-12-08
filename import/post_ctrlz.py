import ctypes, time
from ctypes import wintypes

u32 = ctypes.WinDLL("user32", use_last_error=True)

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

def down(vk, scan):
    u32.PostMessageW(hwnd, 0x0100, vk, 1 | (scan << 16))

def up(vk, scan):
    u32.PostMessageW(hwnd, 0x0101, vk, 0xC0000001 | (scan << 16))

down(0x11, 0x1D)         # Ctrl 按下
time.sleep(0.05)
down(0x5A, 0x2C)         # Z 按下
time.sleep(0.05)
up(0x5A, 0x2C)
time.sleep(0.05)
up(0x11, 0x1D)           # Ctrl 抬起
print("sent ctrl+z")

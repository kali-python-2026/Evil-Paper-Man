"""按住某个键一段时间（PostMessage 方式——本机 SendInput 到不了游戏窗口）

窗口标题现在是动态的（"CPU: ... | X -2 Z -4 | FPS 250"），所以按进程名定位窗口，不再按标题前缀。

用法：
  python post_hold.py 0x53 0x1F 800      # 按住 S 键 800ms
"""
import ctypes, sys, time
from ctypes import wintypes

u32 = ctypes.WinDLL("user32", use_last_error=True)
k32 = ctypes.WinDLL("kernel32", use_last_error=True)
vk = int(sys.argv[1], 0)
scan = int(sys.argv[2], 0)
hold_ms = int(sys.argv[3]) if len(sys.argv) > 3 else 600

# 找到 Luce.exe 的 PID
pid = None
for line in __import__("subprocess").run(
        ["tasklist", "/FI", "IMAGENAME eq Luce.exe", "/FO", "CSV", "/NH"],
        capture_output=True, text=True).stdout.splitlines():
    parts = [p.strip('"') for p in line.split('","')]
    if parts and parts[0].strip('"').lower() == "luce.exe":
        pid = int(parts[1])
        break
assert pid, "Luce.exe 没在跑"

hwnd = None
def cb(h, _):
    global hwnd
    p = wintypes.DWORD()
    u32.GetWindowThreadProcessId(h, ctypes.byref(p))
    if p.value == pid and u32.IsWindowVisible(h):
        buf = ctypes.create_unicode_buffer(512)
        u32.GetWindowTextW(h, buf, 512)
        if buf.value:
            hwnd = h
            return False
    return True
u32.EnumWindows(ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)(cb), 0)
assert hwnd, "no Evil Luce window"

lp_down = 1 | (scan << 16)
lp_up = 0xC0000001 | (scan << 16)
u32.PostMessageW(hwnd, 0x0100, vk, lp_down)     # WM_KEYDOWN
time.sleep(hold_ms / 1000.0)
u32.PostMessageW(hwnd, 0x0101, vk, lp_up)       # WM_KEYUP
print("held vk", vk, "for", hold_ms, "ms ->", hwnd)

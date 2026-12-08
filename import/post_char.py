"""往 Luce 窗口 PostMessage 一串字符（WM_CHAR），用于往输入框里打字。

用法：python post_char.py 2
"""
import ctypes, sys, time, subprocess
from ctypes import wintypes

u32 = ctypes.WinDLL("user32", use_last_error=True)
text = sys.argv[1]

pid = None
for line in subprocess.run(["tasklist", "/FI", "IMAGENAME eq Luce.exe", "/FO", "CSV", "/NH"],
                           capture_output=True, text=True).stdout.splitlines():
    parts = [p.strip('"') for p in line.split('","')]
    if parts and parts[0].strip('"').lower() == "luce.exe":
        pid = int(parts[1]); break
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
            hwnd = h; return False
    return True
u32.EnumWindows(ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)(cb), 0)
assert hwnd, "no Evil Luce window"

for ch in text:
    u32.PostMessageW(hwnd, 0x0102, ord(ch), 1)   # WM_CHAR
    time.sleep(0.08)
print("posted chars", repr(text), "->", hwnd)

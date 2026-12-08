import ctypes
import sys
import time
from ctypes import wintypes

user32 = ctypes.WinDLL("user32", use_last_error=True)

ULONG_PTR = ctypes.c_ulonglong if ctypes.sizeof(ctypes.c_void_p) == 8 else ctypes.c_ulong


class KEYBDINPUT(ctypes.Structure):
    _fields_ = [
        ("wVk", wintypes.WORD),
        ("wScan", wintypes.WORD),
        ("dwFlags", wintypes.DWORD),
        ("time", wintypes.DWORD),
        ("dwExtraInfo", ULONG_PTR),
    ]


class _INPUTUNION(ctypes.Union):
    _fields_ = [("ki", KEYBDINPUT)]


class INPUT(ctypes.Structure):
    _fields_ = [("type", wintypes.DWORD), ("u", _INPUTUNION)]


def send_key(vk, scan, up):
    inp = INPUT()
    inp.type = 1  # INPUT_KEYBOARD
    inp.u.ki.wVk = vk
    inp.u.ki.wScan = scan
    inp.u.ki.dwFlags = 0x0002 if up else 0x0000
    inp.u.ki.time = 0
    inp.u.ki.dwExtraInfo = 0
    user32.SendInput(1, ctypes.byref(inp), ctypes.sizeof(INPUT))


def main():
    vk = int(sys.argv[1], 0)
    scan = int(sys.argv[2], 0)
    hold = float(sys.argv[3]) if len(sys.argv) > 3 else 1.0

    # 先找 Luce 并置前台（SendInput 只送给前台窗口）
    hwnd = None

    def cb(h, _):
        nonlocal hwnd
        buf = ctypes.create_unicode_buffer(256)
        user32.GetWindowTextW(h, buf, 256)
        if buf.value.startswith("Evil Luce"):   # 标题栏带实时占用数字，只比较前缀
            hwnd = h
            return False
        return True

    user32.EnumWindows(ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)(cb), 0)
    if hwnd:
        user32.SetForegroundWindow(hwnd)

    time.sleep(0.25)
    send_key(vk, scan, False)
    time.sleep(hold)
    send_key(vk, scan, True)
    print("hold %s for %.2fs (vk=%d scan=%d)" % (sys.argv[1], hold, vk, scan))


main()

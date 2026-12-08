import ctypes, time, sys
from ctypes import wintypes

u32 = ctypes.WinDLL("user32", use_last_error=True)
k32 = ctypes.WinDLL("kernel32", use_last_error=True)
ULONG_PTR = ctypes.c_ulonglong if ctypes.sizeof(ctypes.c_void_p) == 8 else ctypes.c_ulong


class KI(ctypes.Structure):
    _fields_ = [("wVk", wintypes.WORD), ("wScan", wintypes.WORD), ("dwFlags", wintypes.DWORD),
                ("time", wintypes.DWORD), ("dwExtraInfo", ULONG_PTR)]


class U(ctypes.Union):
    _fields_ = [("ki", KI)]


class INPUT(ctypes.Structure):
    _fields_ = [("type", wintypes.DWORD), ("u", U)]


vk = int(sys.argv[1], 0); scan = int(sys.argv[2], 0); hold = float(sys.argv[3])

hwnd = None
def cb(h, _):
    global hwnd
    buf = ctypes.create_unicode_buffer(256)
    u32.GetWindowTextW(h, buf, 256)
    if buf.value.startswith("Evil Luce"):
        hwnd = h; return False
    return True
u32.EnumWindows(ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)(cb), 0)

fg = u32.GetForegroundWindow()
tid_fg = u32.GetWindowThreadProcessId(fg, None)
tid_me = k32.GetCurrentThreadId()
u32.AttachThreadInput(tid_me, tid_fg, True)
u32.ShowWindow(hwnd, 9)
ok = u32.SetForegroundWindow(hwnd)
u32.SetFocus(hwnd)
u32.AttachThreadInput(tid_me, tid_fg, False)
print("setfg", ok, "fg now", u32.GetForegroundWindow() == hwnd)
time.sleep(0.3)

def key(up):
    inp = INPUT(); inp.type = 1
    inp.u.ki.wVk = vk; inp.u.ki.wScan = scan
    inp.u.ki.dwFlags = 0x0002 if up else 0
    u32.SendInput(1, ctypes.byref(inp), ctypes.sizeof(INPUT))

key(False); time.sleep(hold); key(True)
print("sent vk", vk)

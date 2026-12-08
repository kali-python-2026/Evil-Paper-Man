import ctypes, time
from ctypes import wintypes
from PIL import Image

u32 = ctypes.WinDLL("user32", use_last_error=True)
g32 = ctypes.WinDLL("gdi32", use_last_error=True)
u32.EnumWindows.argtypes = [ctypes.c_void_p, ctypes.c_void_p]
u32.IsWindowVisible.argtypes = [wintypes.HWND]
u32.GetWindowTextA.argtypes = [wintypes.HWND, ctypes.c_char_p, ctypes.c_int]


def find():
    res = []
    def cb(h, p):
        if u32.IsWindowVisible(h):
            buf = ctypes.create_string_buffer(256)
            u32.GetWindowTextA(h, buf, 256)
            if buf.value.decode("utf-8", "ignore").startswith("Evil Luce"):
                res.append(h)
        return True
    u32.EnumWindows(ctypes.cast(ctypes.WINFUNCTYPE(ctypes.c_bool, wintypes.HWND, wintypes.LPARAM)(cb),
                                ctypes.c_void_p), None)
    return res[0] if res else None

h = find()
assert h
r = wintypes.RECT(); u32.GetClientRect(h, ctypes.byref(r))
cw, ch = r.right, r.bottom
pt = wintypes.POINT(0, 0); u32.ClientToScreen(h, ctypes.byref(pt)); sx, sy = pt.x, pt.y

class BIH(ctypes.Structure):
    _fields_ = [("biSize", wintypes.DWORD), ("biWidth", wintypes.LONG), ("biHeight", wintypes.LONG),
                ("biPlanes", wintypes.WORD), ("biBitCount", wintypes.WORD), ("biCompression", wintypes.DWORD),
                ("biSizeImage", wintypes.DWORD), ("biXPelsPerMeter", wintypes.LONG),
                ("biYPelsPerMeter", wintypes.LONG), ("biClrUsed", wintypes.DWORD), ("biClrImportant", wintypes.DWORD)]

def grab():
    wdc = u32.GetWindowDC(h)
    mdc = g32.CreateCompatibleDC(wdc)
    bmp = g32.CreateCompatibleBitmap(wdc, cw, ch)
    g32.SelectObject(mdc, bmp)
    u32.PrintWindow(h, mdc, 2)
    b = ctypes.create_string_buffer(cw * ch * 4)
    bi = BIH(); bi.biSize = 40; bi.biWidth = cw; bi.biHeight = -ch; bi.biPlanes = 1; bi.biBitCount = 32
    g32.GetDIBits(mdc, bmp, 0, ch, b, ctypes.byref(bi), 0)
    g32.DeleteObject(bmp); g32.DeleteDC(mdc); u32.ReleaseDC(h, wdc)
    return Image.frombuffer("RGBA", (cw, ch), b, "raw", "BGRA", 0, 1).convert("RGB")

def measure(img):
    px = img.load()
    x0 = y0 = 10 ** 9; x1 = y1 = -1; n = 0
    for y in range(850, min(1080, img.height)):
        for x in range(170, 350):
            c = px[x, y]
            if c[0] > 200 and c[1] > 200 and c[2] > 200:
                n += 1
                x0 = min(x0, x); x1 = max(x1, x); y0 = min(y0, y); y1 = max(y1, y)
    return (0 if not n else x1 - x0 + 1, 0 if not n else y1 - y0 + 1)

u32.SetCursorPos(sx + 1400, sy + 300); time.sleep(0.3)
print("idle", measure(grab()))

u32.SetCursorPos(sx + 258, sy + 966); time.sleep(0.2)
u32.mouse_event(0x0002, 0, 0, 0, 0); u32.mouse_event(0x0004, 0, 0, 0, 0)
u32.SetCursorPos(sx + 1400, sy + 300)
best = None
for i in range(24):
    m = measure(grab())
    if m[0]:
        best = m if (best is None or m[0] < best[0]) else best
        print(i, m)
print("min", best)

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

h = find(); assert h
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

BOX = (170, 855, 355, 1060)

u32.SetCursorPos(sx + 1400, sy + 300); time.sleep(0.3)
u32.SetCursorPos(sx + 258, sy + 966); time.sleep(0.3)
hover = grab().crop(BOX); hover.save(r"D:\Evil Luce\import\press_hover.png")

u32.mouse_event(0x0002, 0, 0, 0, 0)
shots = []
for i in range(3):
    shots.append(grab().crop(BOX))
u32.mouse_event(0x0004, 0, 0, 0, 0)

def white(img):
    px = img.load(); n = 0
    for y in range(img.height):
        for x in range(img.width):
            c = px[x, y]
            if c[0] > 200 and c[1] > 200 and c[2] > 200:
                n += 1
    return n

best = max(shots, key=white)   # 悬停时剪影是暖黄，按下那张白色像素反而少；这里只要"哪张最小"
small = min(shots, key=white)
small.save(r"D:\Evil Luce\import\press_down.png")
print("hover white", white(hover), "shots", [white(s) for s in shots])

# 左右并排：悬停（未按下）vs 按下
w, hh = hover.size
out = Image.new("RGB", (w * 2 + 12, hh), (255, 255, 255))
out.paste(hover, (0, 0)); out.paste(small, (w + 12, 0))
out.resize(((w * 2 + 12) * 2, hh * 2), Image.LANCZOS).save(r"D:\Evil Luce\import\press_ab.png")
print("saved press_ab.png", out.size)

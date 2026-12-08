import ctypes, time
from ctypes import wintypes
from PIL import Image

u32 = ctypes.WinDLL("user32", use_last_error=True)
g32 = ctypes.WinDLL("gdi32", use_last_error=True)


def find():
    import subprocess
    pid = None
    for line in subprocess.check_output(['tasklist', '/FI', 'IMAGENAME eq Luce.exe']).decode('gbk', 'ignore').splitlines():
        if 'Luce.exe' in line:
            pid = int(line.split()[1]); break
    if pid is None:
        return None
    res = []
    def cb(h, p):
        proc = wintypes.DWORD()
        u32.GetWindowThreadProcessId(h, ctypes.byref(proc))
        if proc.value == pid and u32.IsWindowVisible(h):
            rr = wintypes.RECT(); u32.GetClientRect(h, ctypes.byref(rr))
            if rr.right > 200:
                res.append((rr.right * rr.bottom, h))
        return True
    u32.EnumWindows(ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)(cb), 0)
    if not res:
        return None
    res.sort(reverse=True)
    return res[0][1]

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

BOX = (0, 0, 700, 200)

def shot(name, x, y):
    u32.SetCursorPos(sx + x, sy + y)
    u32.mouse_event(0x0001, 0, 0, 0, 0)
    time.sleep(0.35)
    img = grab()
    img.crop(BOX).save(rf"D:\Evil Luce\import\{name}.png")
    img.save(rf"D:\Evil Luce\import\{name}_full.png")
    print(name, "at", x, y)

shot("tip_head", 95, 75)     # 头像正中
shot("tip_bar", 300, 40)     # 最上面那条（粉）
shot("tip_off", 900, 600)    # 移开

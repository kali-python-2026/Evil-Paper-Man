import ctypes, time, subprocess
from ctypes import wintypes
from PIL import Image

user32 = ctypes.windll.user32
gdi32 = ctypes.windll.gdi32
WM_KEYDOWN, WM_KEYUP = 0x0100, 0x0101
WM_MOUSEMOVE, WM_LBUTTONDOWN, WM_LBUTTONUP = 0x0200, 0x0201, 0x0202


def find_window():
    pid = None
    for p in subprocess.check_output(['tasklist', '/FI', 'IMAGENAME eq Luce.exe']).decode('gbk', 'ignore').splitlines():
        if 'Luce.exe' in p:
            pid = int(p.split()[1]); break
    if pid is None:
        raise SystemExit('Luce 未运行')
    res = []
    EnumProc = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)

    def cb(hwnd, lp):
        q = wintypes.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(q))
        if q.value == pid and user32.IsWindowVisible(hwnd):
            r = wintypes.RECT()
            user32.GetWindowRect(hwnd, ctypes.byref(r))
            if r.right - r.left > 200:
                res.append((hwnd, r.right - r.left, r.bottom - r.top))
        return True
    user32.EnumWindows(EnumProc(cb), 0)
    return res[0]


def shot(hwnd, w, h, out):
    hdc = user32.GetWindowDC(hwnd)
    mdc = gdi32.CreateCompatibleDC(hdc)
    bmp = gdi32.CreateCompatibleBitmap(hdc, w, h)
    gdi32.SelectObject(mdc, bmp)
    user32.PrintWindow(hwnd, mdc, 2)

    class BIH(ctypes.Structure):
        _fields_ = [('biSize', wintypes.DWORD), ('biWidth', wintypes.LONG), ('biHeight', wintypes.LONG),
                    ('biPlanes', wintypes.WORD), ('biBitCount', wintypes.WORD), ('biCompression', wintypes.DWORD),
                    ('biSizeImage', wintypes.DWORD), ('biXPelsPerMeter', wintypes.LONG), ('biYPelsPerMeter', wintypes.LONG),
                    ('biClrUsed', wintypes.DWORD), ('biClrImportant', wintypes.DWORD)]
    bi = BIH(); bi.biSize = ctypes.sizeof(BIH); bi.biWidth = w; bi.biHeight = -h
    bi.biPlanes = 1; bi.biBitCount = 32; bi.biCompression = 0
    buf = ctypes.create_string_buffer(w * h * 4)
    gdi32.GetDIBits(mdc, bmp, 0, h, buf, ctypes.byref(bi), 0)
    Image.frombuffer('RGBA', (w, h), buf.raw, 'raw', 'BGRA', 0, 1).convert('RGB').save(out)


lp = lambda x, y: (x & 0xFFFF) | ((y & 0xFFFF) << 16)

hwnd, w, h = find_window()
user32.ShowWindow(hwnd, 5)
user32.SetForegroundWindow(hwnd)
time.sleep(0.5)
cx, cy = w // 2, h // 2 + 40


def drag(dx):
    user32.PostMessageW(hwnd, WM_MOUSEMOVE, 0, lp(cx, cy))
    time.sleep(0.06)
    user32.PostMessageW(hwnd, WM_LBUTTONDOWN, 1, lp(cx, cy))
    time.sleep(0.04)
    for j in range(1, 6):
        user32.PostMessageW(hwnd, WM_MOUSEMOVE, 1, lp(cx + dx // 5 * j, cy))
        time.sleep(0.05)
    user32.PostMessageW(hwnd, WM_LBUTTONUP, 0, lp(cx + dx, cy))
    time.sleep(0.3)


def hold(vk, scan, secs):
    lp_down = (scan << 8) | 0x00000001
    lp_up = (scan << 8) | 0xC0000001
    user32.PostMessageW(hwnd, WM_KEYDOWN, vk, lp_down)
    time.sleep(secs)
    user32.PostMessageW(hwnd, WM_KEYUP, vk, lp_up)
    time.sleep(0.25)


# 右转约 20°，再往前压一段，逐段出图找金矿近景
drag(70)
hold(0x57, 0x11, 2.0)
shot(hwnd, w, h, r'D:\Evil Luce\import\gold_w1.png')
drag(70)
hold(0x57, 0x11, 2.0)
shot(hwnd, w, h, r'D:\Evil Luce\import\gold_w2.png')
drag(70)
hold(0x57, 0x11, 2.0)
shot(hwnd, w, h, r'D:\Evil Luce\import\gold_w3.png')
print('done')

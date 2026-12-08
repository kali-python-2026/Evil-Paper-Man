import ctypes, time, subprocess
from ctypes import wintypes
from PIL import Image

user32 = ctypes.windll.user32
gdi32 = ctypes.windll.gdi32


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
        p = wintypes.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(p))
        if p.value == pid and user32.IsWindowVisible(hwnd):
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
    Image.frombuffer('RGBA', (w, h), buf.raw, 'raw', 'BGRA', 0, 1).convert('RGB').save(out, quality=92)


WM_KEYDOWN, WM_KEYUP = 0x0100, 0x0101
SC_W, SC_S = 0x11, 0x1F


def key(hwnd, vk, sc, down, repeat=0):
    lp = (sc << 8) | 0x00000001 | (0x40000000 if not down else 0) | repeat
    user32.PostMessageW(hwnd, WM_KEYDOWN if down else WM_KEYUP, vk, lp)


hwnd, w, h = find_window()
print('hwnd', hwnd)
shot(hwnd, w, h, r'D:\Evil Luce\import\k0.jpg')

key(hwnd, 0x57, SC_W, True)
for i, delay in enumerate([0.12, 0.12, 0.12, 0.12]):
    time.sleep(delay)
    shot(hwnd, w, h, r'D:\Evil Luce\import\k_w%d.jpg' % i)
key(hwnd, 0x57, SC_W, False)
time.sleep(0.5)
shot(hwnd, w, h, r'D:\Evil Luce\import\k_stop.jpg')

key(hwnd, 0x53, SC_S, True)
time.sleep(0.35)
shot(hwnd, w, h, r'D:\Evil Luce\import\k_s.jpg')
key(hwnd, 0x53, SC_S, False)
time.sleep(0.5)
shot(hwnd, w, h, r'D:\Evil Luce\import\k_end.jpg')
print('done')

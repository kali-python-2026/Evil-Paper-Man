import ctypes, time, subprocess, sys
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


WM_MOUSEMOVE, WM_LBUTTONDOWN, WM_LBUTTONUP = 0x0200, 0x0201, 0x0202
lp = lambda x, y: (x & 0xFFFF) | ((y & 0xFFFF) << 16)

hwnd, w, h = find_window()
cx, cy = w // 2, h // 2 + 40
print('hwnd', hwnd, w, h)

# 先发一次普通移动，把 SDL 自己的"上次鼠标位置"对齐到 (cx, cy)，
# 否则第一次拖动会算出一个巨大的 yrel，pitch 直接被顶到上限（画面朝天/朝地）
user32.PostMessageW(hwnd, WM_MOUSEMOVE, 0, lp(cx, cy))
time.sleep(0.2)

tag = sys.argv[1] if len(sys.argv) > 1 else 'sw'
shot(hwnd, w, h, r'D:\Evil Luce\import\%s_a.jpg' % tag)

# 每一"笔"从 (cx,cy) 拖 300px 再松开，累计转 1.5 rad ≈ 86°；连拖 4 笔 ≈ 340°，正好绕过侧身到背面
for k in range(4):
    user32.PostMessageW(hwnd, WM_MOUSEMOVE, 0, lp(cx, cy))
    time.sleep(0.08)
    user32.PostMessageW(hwnd, WM_LBUTTONDOWN, 1, lp(cx, cy))
    time.sleep(0.05)
    for j in range(1, 6):
        user32.PostMessageW(hwnd, WM_MOUSEMOVE, 1, lp(cx + 60 * j, cy))
        time.sleep(0.06)
    user32.PostMessageW(hwnd, WM_LBUTTONUP, 0, lp(cx + 300, cy))
    time.sleep(0.25)
    shot(hwnd, w, h, r'D:\Evil Luce\import\%s_%d.jpg' % (tag, k))

print('done')

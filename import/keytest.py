import ctypes, sys, time, subprocess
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
        return None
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
    return res[0] if res else None


def shot(out):
    t = find_window()
    hwnd, w, h = t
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


KEYEVENTF_KEYUP = 0x0002

hwnd, w, h = find_window()
user32.SetForegroundWindow(hwnd)
time.sleep(0.4)
shot(r'D:\Evil Luce\import\key_0_idle.jpg')

user32.keybd_event(ord('W'), 0x11, 0, 0)      # W 按下
time.sleep(0.25); shot(r'D:\Evil Luce\import\key_1_w025.jpg')
time.sleep(0.45); shot(r'D:\Evil Luce\import\key_2_w070.jpg')
user32.keybd_event(ord('W'), 0x11, KEYEVENTF_KEYUP, 0)   # 松开
time.sleep(0.6); shot(r'D:\Evil Luce\import\key_3_stop.jpg')

user32.keybd_event(ord('S'), 0x1F, 0, 0)      # S 按下
time.sleep(0.5); shot(r'D:\Evil Luce\import\key_4_s.jpg')
user32.keybd_event(ord('S'), 0x1F, KEYEVENTF_KEYUP, 0)
time.sleep(0.5); shot(r'D:\Evil Luce\import\key_5_end.jpg')
print('done')

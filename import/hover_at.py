"""把鼠标悬停到某个 client 坐标，等一会儿再截一张图（不点击）

用法：python hover_at.py 300 44 D:\Evil Luce\import\hover1.jpg
"""
import ctypes, subprocess, sys, time
from ctypes import wintypes
from PIL import Image

cx, cy = int(sys.argv[1]), int(sys.argv[2])
out = sys.argv[3] if len(sys.argv) > 3 else 'D:\\Evil Luce\\import\\hover.jpg'

user32 = ctypes.windll.user32
gdi32 = ctypes.windll.gdi32

pid = None
for p in subprocess.check_output(['tasklist', '/FI', 'IMAGENAME eq Luce.exe']).decode('gbk', 'ignore').splitlines():
    if 'Luce.exe' in p:
        pid = int(p.split()[1])
        break
assert pid, 'no Luce process'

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
hwnd, w, h = res[0]

user32.ShowWindow(hwnd, 5)
user32.SetForegroundWindow(hwnd)
time.sleep(0.2)
pt = wintypes.POINT(cx, cy)
user32.ClientToScreen(hwnd, ctypes.byref(pt))
user32.SetCursorPos(pt.x, pt.y)
time.sleep(0.5)          # 让悬停状态被引擎采到并画出提示

hdc = user32.GetWindowDC(hwnd)
mdc = gdi32.CreateCompatibleDC(hdc)
bmp = gdi32.CreateCompatibleBitmap(hdc, w, h)
gdi32.SelectObject(mdc, bmp)
user32.PrintWindow(hwnd, mdc, 2)

class BIH(ctypes.Structure):
    _fields_ = [('biSize', wintypes.DWORD), ('biWidth', wintypes.LONG), ('biHeight', wintypes.LONG),
                ('biPlanes', wintypes.WORD), ('biBitCount', wintypes.WORD), ('biCompression', wintypes.DWORD),
                ('biSizeImage', wintypes.DWORD), ('biXPelsPerMeter', wintypes.LONG), ('biClrUsed', wintypes.DWORD),
                ('biClrImportant', wintypes.DWORD)]

bi = BIH()
bi.biSize = ctypes.sizeof(BIH)
bi.biWidth = w
bi.biHeight = -h
bi.biPlanes = 1
bi.biBitCount = 32
bi.biCompression = 0
buf = ctypes.create_string_buffer(w * h * 4)
gdi32.GetDIBits(mdc, bmp, 0, h, buf, ctypes.byref(bi), 0)
img = Image.frombuffer('RGBA', (w, h), buf.raw, 'raw', 'BGRA', 0, 1).convert('RGB')
img.save(out, quality=92)
print('hovered client', cx, cy, '-> saved', out, img.size)

import ctypes, sys, csv, io, subprocess
from ctypes import wintypes
from PIL import Image

out = sys.argv[1] if len(sys.argv) > 1 else 'D:\\Evil Paper Man\\import\\shot.jpg'
exe = sys.argv[2] if len(sys.argv) > 2 else 'Evil Paper Man.exe'

user32 = ctypes.windll.user32
gdi32 = ctypes.windll.gdi32

def pids(name):
    raw = subprocess.check_output(['tasklist', '/FI', 'IMAGENAME eq %s' % name, '/FO', 'CSV', '/NH'],
                                  creationflags=0x08000000).decode('gbk', 'ignore')
    got = []
    for row in csv.reader(io.StringIO(raw)):
        if len(row) >= 2 and row[0].lower() == name.lower():
            got.append(int(row[1].replace(',', '')))
    return got

# 同名进程可能不止一个（残留实例 / 调试实例），取面积最大的那个可见窗口
want = set(pids(exe))
best = None
EnumProc = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
def cb(hwnd, lp):
    global best
    p = wintypes.DWORD()
    user32.GetWindowThreadProcessId(hwnd, ctypes.byref(p))
    if p.value in want and user32.IsWindowVisible(hwnd):
        r = wintypes.RECT()
        user32.GetWindowRect(hwnd, ctypes.byref(r))
        w, h = r.right - r.left, r.bottom - r.top
        if w > 200 and h > 200 and (best is None or w * h > best[1] * best[2]):
            best = (hwnd, w, h)
    return True

user32.EnumWindows(EnumProc(cb), 0)
if not best:
    print('no window')
    sys.exit(1)

hwnd, w, h = best
hdc = user32.GetWindowDC(hwnd)
mdc = gdi32.CreateCompatibleDC(hdc)
bmp = gdi32.CreateCompatibleBitmap(hdc, w, h)
gdi32.SelectObject(mdc, bmp)
user32.PrintWindow(hwnd, mdc, 2)

class BITMAPINFOHEADER(ctypes.Structure):
    _fields_ = [('biSize', wintypes.DWORD), ('biWidth', wintypes.LONG), ('biHeight', wintypes.LONG),
                ('biPlanes', wintypes.WORD), ('biBitCount', wintypes.WORD), ('biCompression', wintypes.DWORD),
                ('biSizeImage', wintypes.DWORD), ('biXPelsPerMeter', wintypes.LONG), ('biYPelsPerMeter', wintypes.LONG),
                ('biClrUsed', wintypes.DWORD), ('biClrImportant', wintypes.DWORD)]

bi = BITMAPINFOHEADER()
bi.biSize = ctypes.sizeof(BITMAPINFOHEADER)
bi.biWidth = w
bi.biHeight = -h
bi.biPlanes = 1
bi.biBitCount = 32
bi.biCompression = 0
buf = ctypes.create_string_buffer(w * h * 4)
gdi32.GetDIBits(mdc, bmp, 0, h, buf, ctypes.byref(bi), 0)
img = Image.frombuffer('RGBA', (w, h), buf.raw, 'raw', 'BGRA', 0, 1).convert('RGB')
img.save(out, quality=92)
print('saved', out, img.size, 'pids', want)

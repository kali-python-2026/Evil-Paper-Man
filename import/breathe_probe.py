"""呼吸动画探针：连拍 N 帧，量史莱姆"顶边高度"随时间的变化

思路：史莱姆正上方是纯净天空（天蓝 B 明显大于 G），所以沿史莱姆中线那一列自上而下扫描，
第一个"不是天空"的像素就是史莱姆的顶边（外圈压深那一层）。中线 x 由眼白（近白像素）的
包围盒中心给出 —— 眼睛在身体顶上，永远贴着史莱姆的中轴。

顶边上下摆 = 缩放 ±4.5%（0.62 米 → ±2.8cm）+ 上下浮动 ≤1.2cm，实机上应能看到十几像素的来回。

用法：python breathe_probe.py D:\Evil Luce\import\breathe
"""
import ctypes, subprocess, sys, time
from ctypes import wintypes
from PIL import Image

out_base = sys.argv[1] if len(sys.argv) > 1 else 'D:\\Evil Luce\\import\\breathe'
N = 16
GAP_MS = 150

user32 = ctypes.windll.user32
gdi32 = ctypes.windll.gdi32


def find():
    pid = None
    for p in subprocess.check_output(['tasklist', '/FI', 'IMAGENAME eq Luce.exe']).decode('gbk', 'ignore').splitlines():
        if 'Luce.exe' in p:
            pid = int(p.split()[1])
            break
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


class BIH(ctypes.Structure):
    _fields_ = [('biSize', wintypes.DWORD), ('biWidth', wintypes.LONG), ('biHeight', wintypes.LONG),
                ('biPlanes', wintypes.WORD), ('biBitCount', wintypes.WORD), ('biCompression', wintypes.DWORD),
                ('biSizeImage', wintypes.DWORD), ('biXPelsPerMeter', wintypes.LONG), ('biClrUsed', wintypes.DWORD),
                ('biClrImportant', wintypes.DWORD)]


def grab(hwnd, w, h):
    hdc = user32.GetWindowDC(hwnd)
    mdc = gdi32.CreateCompatibleDC(hdc)
    bmp = gdi32.CreateCompatibleBitmap(hdc, w, h)
    gdi32.SelectObject(mdc, bmp)
    user32.PrintWindow(hwnd, mdc, 2)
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
    gdi32.DeleteObject(bmp)
    gdi32.DeleteDC(mdc)
    user32.ReleaseDC(hwnd, hdc)
    return img


def sky(p):
    r, g, b = p
    return b > g + 18 and b > 190


t = find()
if not t:
    print('no window')
    sys.exit(1)
hwnd, w, h = t

frames = []
for i in range(N):
    frames.append(grab(hwnd, w, h))
    time.sleep(GAP_MS / 1000.0)

# 第一帧里找眼白（近白像素）定位史莱姆中轴
px = frames[0].load()
xs, ys = [], []
for y in range(int(h * 0.35), int(h * 0.80)):
    for x in range(int(w * 0.40), int(w * 0.85)):
        r, g, b = px[x, y]
        if r > 235 and g > 235 and b > 235:
            xs.append(x)
            ys.append(y)
if not xs:
    print('没找到眼白，史莱姆可能不在画面里')
    sys.exit(1)
cx = (min(xs) + max(xs)) // 2
print(f'史莱姆中轴 x={cx}（眼白 {len(xs)} px，范围 x {min(xs)}..{max(xs)}  y {min(ys)}..{max(ys)}）')

tops, crops = [], []
for i, img in enumerate(frames):
    p = img.load()
    top = None
    for y in range(int(h * 0.25), int(h * 0.90)):
        # 中轴左右各 12 列取多数，抗单像素噪点
        hits = sum(1 for x in range(cx - 12, cx + 13, 3) if not sky(p[x, y]))
        if hits >= 6:
            top = y
            break
    tops.append(top)
    print(f'frame {i:02d}: 顶边 y = {top}')
    if top:
        crops.append(img.crop((cx - 110, top - 12, cx + 110, top + 165)))

print('顶边范围', min(t for t in tops if t), '..', max(t for t in tops if t),
      '→ 摆幅', max(t for t in tops if t) - min(t for t in tops), 'px')

if crops:
    cw, chh = crops[0].size
    mont = Image.new('RGB', (cw * 8, chh * 2), (20, 20, 20))
    for i, c in enumerate(crops[:16]):
        mont.paste(c, ((i % 8) * cw, (i // 8) * chh))
    mont.save(out_base + '_montage.png')
    print('saved', out_base + '_montage.png', mont.size)

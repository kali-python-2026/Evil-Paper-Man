# -*- coding: utf-8 -*-
"""拼对比图：参考图 -> 载入画布（同位覆盖）-> 导出 PNG；并测 Ctrl+Z 撤销载入"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt, glob
from PIL import Image, ImageDraw

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP = r"D:\Evil Luce\x64\Release"
OUT = r"D:\Evil Luce\import"
u32 = ctypes.WinDLL("user32"); g32 = ctypes.WinDLL("gdi32")

# 参考图：整片红 + 白色十字，方便看「被画布盖住/没被盖住」
rf = Image.new("RGBA", (1000, 1000), (210, 70, 70, 255))
d = ImageDraw.Draw(rf)
d.line([500, 0, 500, 1000], fill=(255, 255, 255, 255), width=6)
d.line([0, 500, 1000, 500], fill=(255, 255, 255, 255), width=6)
d.text((60, 60), "REF", fill=(255, 255, 0, 255))
rf.save(os.path.join(OUT, "ref_p.png"))

cv = Image.new("RGBA", (1000, 1000), (0, 0, 0, 0))
d = ImageDraw.Draw(cv)
d.rectangle([150, 150, 450, 450], fill=(60, 200, 120, 255))     # 绿块（盖住参考图）
d.rectangle([520, 520, 880, 600], fill=(80, 140, 240, 255))     # 蓝条
d.ellipse([120, 620, 360, 860], fill=(250, 250, 255, 140))      # 半透明白
cv.save(os.path.join(OUT, "cv_p.png"))


def find_hwnd(pid, cls, minw=0):
    found = []

    @ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
    def cb(h, l):
        p = wt.DWORD(); u32.GetWindowThreadProcessId(h, ctypes.byref(p))
        b = ctypes.create_unicode_buffer(64); u32.GetClassNameW(h, b, 64)
        if p.value == pid and b.value == cls and u32.IsWindowVisible(h):
            r = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(r))
            if (r.right - r.left) >= minw: found.append(h)
        return True
    u32.EnumWindows(cb, 0)
    return found


def grab(hwnd, path):
    wr = wt.RECT(); u32.GetWindowRect(hwnd, ctypes.byref(wr))
    w, hgt = wr.right - wr.left, wr.bottom - wr.top
    hdc = u32.GetWindowDC(hwnd); mdc = g32.CreateCompatibleDC(hdc)
    bmp = g32.CreateCompatibleBitmap(hdc, w, hgt); g32.SelectObject(mdc, bmp)
    u32.PrintWindow(hwnd, mdc, 2)

    class BIH(ctypes.Structure):
        _fields_ = [("biSize", wt.DWORD), ("biWidth", wt.LONG), ("biHeight", wt.LONG),
                    ("biPlanes", wt.WORD), ("biBitCount", wt.WORD), ("biCompression", wt.DWORD),
                    ("biSizeImage", wt.DWORD), ("biXPelsPerMeter", wt.LONG), ("biYPelsPerMeter", wt.LONG),
                    ("biClrUsed", wt.DWORD), ("biClrImportant", wt.DWORD)]
    bi = BIH(); bi.biSize = ctypes.sizeof(BIH); bi.biWidth = w; bi.biHeight = -hgt
    bi.biPlanes = 1; bi.biBitCount = 32; bi.biCompression = 0
    buf = ctypes.create_string_buffer(w * hgt * 4)
    g32.GetDIBits(mdc, bmp, 0, hgt, buf, ctypes.byref(bi), 0)
    Image.frombuffer("RGBA", (w, hgt), buf, "raw", "BGRA", 0, 1).convert("RGB").save(os.path.join(OUT, path))
    g32.DeleteObject(bmp); g32.DeleteDC(mdc); u32.ReleaseDC(hwnd, hdc)


def click(x, y):
    u32.SetCursorPos(x, y); time.sleep(0.12)
    u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.07)
    u32.mouse_event(0x0004, 0, 0, 0, 0); time.sleep(0.1)


def ctrl_z():
    u32.keybd_event(0x11, 0, 0, 0); time.sleep(0.05)
    u32.keybd_event(0x5A, 0, 0, 0); time.sleep(0.05)
    u32.keybd_event(0x5A, 0, 2, 0); time.sleep(0.05)
    u32.keybd_event(0x11, 0, 2, 0); time.sleep(0.5)


logp = os.path.join(OUT, "scanf_clcmp.log")
log = open(logp, "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid, "SDL_app", 1200)[0]
wr = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(wr))
cx, cy = wr.left + 8, wr.top + 39

p.stdin.write(("open " + os.path.join(OUT, "ref_p.png") + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(1.2)
grab(h, "clc_01_ref.png")
p.stdin.write(("opencanvas " + os.path.join(OUT, "cv_p.png") + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(1.4)
grab(h, "clc_02_both.png")
p.stdin.write(b"save\n"); p.stdin.flush(); time.sleep(1.5)

u32.SetForegroundWindow(h); time.sleep(0.3)
click(cx + 700, wr.top + 12); time.sleep(0.3)
ctrl_z(); time.sleep(0.9)
grab(h, "clc_03_undo.png")
p.stdin.write(b"quit\n"); p.stdin.flush(); time.sleep(0.5)
p.kill(); log.close()

# 顶栏条（含新按钮）
top = Image.open(os.path.join(OUT, "clc_02_both.png")).convert("RGB").crop((0, 30, 780, 90))
top = top.resize((top.width * 2, top.height * 2), Image.LANCZOS)
top.save(os.path.join(OUT, "cl_top_new.png"))

parts = sorted(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png")))[-1]
exp = Image.open(parts).convert("RGBA")
print("导出", os.path.basename(parts), exp.size,
      "绿块", exp.getpixel((300, 300)),
      "蓝条", exp.getpixel((700, 560)),
      "半透明白", exp.getpixel((240, 740)),
      "空白(参考图十字处)", exp.getpixel((500, 500)))

# 三格：参考图 / 载入画布后 / 导出 PNG
shots = []
for f in ["clc_01_ref.png", "clc_02_both.png"]:
    im = Image.open(os.path.join(OUT, f)).convert("RGB")
    shots.append(im.crop((8 + 252 - 60, 39 + 50 - 20, 8 + 252 + int(1000 * 0.878) + 60, 39 + 50 + int(1000 * 0.878) + 40)))
ex = exp.copy()
bg = Image.new("RGBA", ex.size, (28, 30, 36, 255))
bg.alpha_composite(ex)
shots.append(bg.convert("RGB"))

H = 560
def fit(im):
    w = int(im.width * H / im.height)
    return im.resize((w, H), Image.LANCZOS)
shots = [fit(s) for s in shots]
W = sum(s.width for s in shots) + 24
out = Image.new("RGB", (W, H + 34), (22, 24, 28))
x = 0
for s, t in zip(shots, ["1 只载入参考图", "2 再载入画布（同位置覆盖）", "3 导出 PNG（不含参考图）"]):
    out.paste(s, (x, 34)); x += s.width + 12
d = ImageDraw.Draw(out)
d.text((8, 10), "1 只载入参考图   |   2 再载入画布（同位：画布像素优先）   |   3 导出 PNG（不带参考图）", fill=(230, 230, 235))
out.save(os.path.join(OUT, "cl_cmp.png"))
print("拼图", out.size)
print("---- log tail ----")
print(open(logp, encoding="utf-8", errors="replace").read()[-700:])

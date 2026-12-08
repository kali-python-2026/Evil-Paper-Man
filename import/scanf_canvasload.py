# -*- coding: utf-8 -*-
"""载入画布：1) 控制台 opencanvas 载入 2) 参考图与画布同位 → 画布优先 3) 导出含画布不含参考图
   4) 载入后还能画笔迹并导出 5) 点「载入画布」按钮会弹原生文件框"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt, glob, re
from PIL import Image, ImageDraw

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP = r"D:\Evil Luce\x64\Release"
OUT = r"D:\Evil Luce\import"
u32 = ctypes.WinDLL("user32")
g32 = ctypes.WinDLL("gdi32")
G = {"ox": 252.0, "oy": 50.0, "scale": 0.878}

# ---- 两张测试图：画布（透明底 + 图形）/ 参考图（整片红，盖满全画布）----
cv = Image.new("RGBA", (1000, 1000), (0, 0, 0, 0))
d = ImageDraw.Draw(cv)
d.rectangle([200, 200, 400, 400], fill=(60, 200, 120, 255))     # 绿块
d.rectangle([500, 500, 900, 560], fill=(80, 140, 240, 255))     # 蓝条
d.rectangle([700, 100, 760, 700], fill=(240, 200, 60, 255))     # 黄竖条
cv.save(os.path.join(OUT, "cv_test.png"))

rf = Image.new("RGBA", (1000, 1000), (220, 60, 60, 255))
rf.save(os.path.join(OUT, "ref_test.png"))


def find_hwnd(pid):
    found = []

    @ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
    def cb(h, l):
        p = wt.DWORD(); u32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u32.IsWindowVisible(h): found.append(h)
        return True
    u32.EnumWindows(cb, 0)
    return found[0] if found else None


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


logp = os.path.join(OUT, "scanf_canvasload.log")
log = open(logp, "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid)
wr = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(wr))


def send(cmd, wait=0.7):
    p.stdin.write((cmd + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(wait)


before = set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png")))

send("open " + os.path.join(OUT, "ref_test.png"), 1.0)          # 参考图：整片红
grab(h, "cl_00_ref.png")
send("opencanvas " + os.path.join(OUT, "cv_test.png"), 1.2)      # 画布：透明底 + 图形
send("state", 0.4)
grab(h, "cl_01_canvas.png")
send("save", 1.3)

# 在画布上再画一笔，确认后续笔迹叠在画布上、导出也带
send("width 20"); send("color 255 40 200"); send("line"); send("300 700 700 700", 0.9)
send("save", 1.3)
grab(h, "cl_02_stroke.png")

# 点顶栏「载入画布」按钮，看有没有弹原生文件框
u32.SetForegroundWindow(h); time.sleep(0.3)
bx = int((8 + 252 + 0) )  # 占位，下面用窗口坐标算
# 按钮位置：客户区左上 (269,76)；按钮 y 12..46，x 由布局决定，截图里约 265..365
u32.SetCursorPos(wr.left + 8 + 310, wr.top + 31 + 29)
time.sleep(0.2)
u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.1)
u32.mouse_event(0x0004, 0, 0, 0, 0)
time.sleep(1.2)

dlgs = []


@ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
def cb(hw, l):
    buf = ctypes.create_unicode_buffer(64)
    u32.GetClassNameW(hw, buf, 64)
    if buf.value == "#32770" and u32.IsWindowVisible(hw):
        dlgs.append(hw)
    return True


u32.EnumWindows(cb, 0)
print("弹框窗口:", dlgs)
for hw in dlgs:
    u32.PostMessageW(hw, 0x0010, 0, 0)     # WM_CLOSE
time.sleep(0.8)

send("quit", 0.4)
time.sleep(0.5)
p.kill(); log.close()

new = sorted(set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png"))) - before)
print("新导出:", new)
if len(new) >= 2:
    for f, tag in [(new[0], "只载入画布"), (new[1], "画布+新笔迹")]:
        im = Image.open(f).convert("RGBA")
        print(tag, os.path.basename(f), im.size)
        for name, xy in [("绿块内(250,250)", (250, 250)), ("蓝条内(600,520)", (600, 520)),
                         ("黄条内(720,300)", (720, 300)), ("透明处(850,900)", (850, 900)),
                         ("新笔迹(500,700)", (500, 700))]:
            print("   ", name, im.getpixel(xy))
print("---- log ----")
print(open(logp, encoding="utf-8", errors="replace").read()[-1600:])

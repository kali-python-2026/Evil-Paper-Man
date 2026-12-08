# -*- coding: utf-8 -*-
"""完整链路：真鼠标点「载入画布」-> 原生框里填路径 -> 确定 -> 画布出现 -> Ctrl+Z 撤销 -> 再载入 -> 保存 PNG"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt, glob
from PIL import Image, ImageDraw

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP = r"D:\Evil Luce\x64\Release"
OUT = r"D:\Evil Luce\import"
u32 = ctypes.WinDLL("user32")
g32 = ctypes.WinDLL("gdi32")
IMG = os.path.join(OUT, "cv_test.png")

cv = Image.new("RGBA", (1000, 1000), (0, 0, 0, 0))
d = ImageDraw.Draw(cv)
d.rectangle([200, 200, 400, 400], fill=(60, 200, 120, 255))
d.rectangle([500, 500, 900, 560], fill=(80, 140, 240, 255))
d.rectangle([700, 100, 760, 700], fill=(240, 200, 60, 255))
d.ellipse([100, 700, 300, 900], fill=(250, 250, 250, 128))   # 半透明，验证 alpha 保留
cv.save(IMG)


def find_hwnd(pid):
    found = []

    @ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
    def cb(h, l):
        p = wt.DWORD(); u32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u32.IsWindowVisible(h):
            b = ctypes.create_unicode_buffer(64); u32.GetClassNameW(h, b, 64)
            r = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(r))
            if b.value == "SDL_app" and (r.right - r.left) > 1200: found.append(h)
        return True
    u32.EnumWindows(cb, 0)
    return found[0]


def find_dlg(pid):
    out = []

    @ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
    def cb(h, l):
        p = wt.DWORD(); u32.GetWindowThreadProcessId(h, ctypes.byref(p))
        b = ctypes.create_unicode_buffer(64); u32.GetClassNameW(h, b, 64)
        if p.value == pid and b.value == "#32770" and u32.IsWindowVisible(h): out.append(h)
        return True
    u32.EnumWindows(cb, 0)
    return out[0] if out else None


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
    u32.SetCursorPos(x, y); time.sleep(0.15)
    u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.08)
    u32.mouse_event(0x0004, 0, 0, 0, 0); time.sleep(0.1)


def ctrl_z():
    u32.keybd_event(0x11, 0, 0, 0); time.sleep(0.05)
    u32.keybd_event(0x5A, 0, 0, 0); time.sleep(0.05)
    u32.keybd_event(0x5A, 0, 2, 0); time.sleep(0.05)
    u32.keybd_event(0x11, 0, 2, 0); time.sleep(0.4)


logp = os.path.join(OUT, "scanf_clflow.log")
log = open(logp, "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid)
wr = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(wr))
cx, cy = wr.left + 8, wr.top + 39

click(cx + 700, wr.top + 12); time.sleep(0.4)          # 点标题栏激活
grab(h, "clf_00_empty.png")
click(cx + 217, cy + 29); time.sleep(2.0)               # 「载入画布」
dlg = find_dlg(p.pid)
print("对话框:", hex(dlg) if dlg else None)
if dlg:
    u32.SetForegroundWindow(dlg); time.sleep(0.3)
    ok = u32.SetDlgItemTextW(dlg, 1148, IMG)
    print("写入文件名:", ok)
    time.sleep(0.3)
    u32.PostMessageW(dlg, 0x0111, 1, 0)                 # WM_COMMAND / IDOK
    time.sleep(2.0)
print("对话框还在吗:", find_dlg(p.pid))
time.sleep(1.0)
grab(h, "clf_01_loaded.png")

before = set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png")))
p.stdin.write(b"save\n"); p.stdin.flush(); time.sleep(1.5)

# 撤销载入
u32.SetForegroundWindow(h); time.sleep(0.3)
click(cx + 700, wr.top + 12); time.sleep(0.3)
ctrl_z(); time.sleep(0.8)
grab(h, "clf_02_undo.png")

# 再载入一次，这次用控制台（顺带验证 opencanvas），然后画笔迹 + 保存
p.stdin.write(("opencanvas " + IMG + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(1.2)
p.stdin.write(b"width 8\ncolor 250 30 60\nline\n"); p.stdin.flush(); time.sleep(0.4)
p.stdin.write(b"150 120 850 120\n"); p.stdin.flush(); time.sleep(0.8)
grab(h, "clf_03_stroke.png")
p.stdin.write(b"save\n"); p.stdin.flush(); time.sleep(1.5)
p.stdin.write(b"quit\n"); p.stdin.flush(); time.sleep(0.5)
p.kill(); log.close()

new = sorted(set(glob.glob(os.path.join(CP, "OutPut", "parts", "part_*.png"))) - before)
print("新导出:", [os.path.basename(x) for x in new])
for f in new:
    im = Image.open(f).convert("RGBA")
    print(os.path.basename(f), im.size,
          "绿块", im.getpixel((250, 250)),
          "半透明圆", im.getpixel((200, 800)),
          "红笔迹", im.getpixel((500, 120)),
          "空白", im.getpixel((950, 950)))
print("---- log ----")
print(open(logp, encoding="utf-8", errors="replace").read()[-1200:])

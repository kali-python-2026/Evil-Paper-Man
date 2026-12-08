# -*- coding: utf-8 -*-
"""直线：真鼠标在 zoom 16 下点起点、拖、落笔；比 画前预览 / 画后笔迹 / 起点标记 三者的 y"""
import subprocess, time, os, glob, ctypes, ctypes.wintypes as wt
from PIL import Image

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
OUT = r"D:\Evil Luce\import"
u32 = ctypes.WinDLL("user32")
g32 = ctypes.WinDLL("gdi32")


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
    im = Image.frombuffer("RGBA", (w, hgt), buf, "raw", "BGRA", 0, 1).convert("RGB")
    im.save(os.path.join(OUT, path))
    g32.DeleteObject(bmp); g32.DeleteDC(mdc); u32.ReleaseDC(hwnd, hdc)
    return im


log = open(os.path.join(OUT, "scanf_align4.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid)
wr = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(wr))
WL, WT = wr.left, wr.top


def send(cmd, wait=0.5):
    p.stdin.write((cmd + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(wait)


def click(px, py, wait=0.7):
    u32.SetForegroundWindow(h); time.sleep(0.12)
    u32.SetCursorPos(px, py); time.sleep(0.18)
    u32.mouse_event(0x0002, 0, 0, 0, 0); u32.mouse_event(0x0004, 0, 0, 0, 0)
    time.sleep(wait)


send("clear", 0.4)
send("line", 0.4)
send("width 1")
send("color 255 60 60")
send("zoom 16", 0.9)
send("state", 0.4)

cx, cy = (wr.left + wr.right) // 2, (wr.top + wr.bottom) // 2
click(cx - 200, cy - 60)                      # 起点
# 鼠标同一水平线上往右拖
u32.SetCursorPos(cx + 200, cy - 60); time.sleep(0.7)
A = grab(h, "align4_before.png")
u32.mouse_event(0x0002, 0, 0, 0, 0); u32.mouse_event(0x0004, 0, 0, 0, 0)
time.sleep(0.8)
B = grab(h, "align4_after.png")
u32.SetCursorPos(cx + 200, cy - 200); time.sleep(0.5)
C = grab(h, "align4_after2.png")              # 鼠标挪走，十字线不挡
send("quit", 0.3)
time.sleep(0.4)
p.kill(); log.close()
txt = open(os.path.join(OUT, "scanf_align4.log"), encoding="utf-8", errors="replace").read()
print([l for l in txt.splitlines() if "[视图]" in l or "直线 #" in l or "待定" in l])


def rows_with(img, pred, x0, x1, y0, y1):
    px = img.load()
    ys = []
    for y in range(y0, y1):
        for x in range(x0, x1):
            r, g, b = px[x, y]
            if pred(r, g, b):
                ys.append(y); break
    return ys


bx = cx - WL; by = cy - WT
# 画后：纯红笔迹
ys = rows_with(C, lambda r, g, b: r > 200 and g < 120 and b < 120, bx - 220, bx + 220, by - 200, by + 120)
print("画后 笔迹 y 范围:", (min(ys), max(ys)) if ys else None, "厚度", (max(ys) - min(ys) + 1) if ys else 0)
# 画前：半透明预览带（红 alpha110 叠在 (46,48,54) 上 ≈ (135,53,55)）
ys2 = rows_with(A, lambda r, g, b: 110 < r < 170 and 35 < g < 75 and 35 < b < 80, bx - 220, bx + 220, by - 200, by + 120)
print("画前 预览带 y 范围:", (min(ys2), max(ys2)) if ys2 else None, "厚度", (max(ys2) - min(ys2) + 1) if ys2 else 0)

if ys and ys2:
    midA = (min(ys2) + max(ys2)) / 2.0
    midB = (min(ys) + max(ys)) / 2.0
    print("预览带中心 %.1f  笔迹中心 %.1f  差 %.1f 屏幕像素" % (midA, midB, midB - midA))

pad = 120
ca = A.crop((bx - 260, by - 120, bx - 20, by + 40)).resize((240 * 2, 160 * 2), Image.NEAREST)
cb = C.crop((bx - 260, by - 120, bx - 20, by + 40)).resize((240 * 2, 160 * 2), Image.NEAREST)
canvas = Image.new("RGB", (ca.width * 2 + 60, ca.height + 40), (30, 30, 34))
canvas.paste(ca, (20, 20)); canvas.paste(cb, (ca.width + 40, 20))
canvas.save(os.path.join(OUT, "align4_cmp.png"))
print("align4_cmp.png", canvas.size)

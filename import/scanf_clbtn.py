# -*- coding: utf-8 -*-
"""只测：真鼠标点顶栏「载入画布」-> 出原生文件框"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP = r"D:\Evil Luce\x64\Release"
OUT = r"D:\Evil Luce\import"
u32 = ctypes.WinDLL("user32")


def find_hwnd(pid):
    found = []

    @ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
    def cb(h, l):
        p = wt.DWORD(); u32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u32.IsWindowVisible(h):
            b = ctypes.create_unicode_buffer(64); u32.GetClassNameW(h, b, 64)
            r = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(r))
            if b.value == "SDL_app" or (r.right - r.left) > 1200:
                found.append(h)
        return True
    u32.EnumWindows(cb, 0)
    return found[0]


def click(x, y):
    u32.SetCursorPos(x, y); time.sleep(0.15)
    u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.08)
    u32.mouse_event(0x0004, 0, 0, 0, 0); time.sleep(0.1)


logp = os.path.join(OUT, "scanf_clbtn.log")
log = open(logp, "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdout=subprocess.DEVNULL, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid)
wr = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(wr))
cx, cy = wr.left + 8, wr.top + 39          # 客户区原点（左边框 8、标题栏 39）
print("窗口", wr.left, wr.top, wr.right, wr.bottom, "客户区原点", cx, cy)

click(cx + 700, wr.top + 12)               # 先点标题栏把窗口点活
time.sleep(0.4)
click(cx + 217, cy + 29)                   # 「载入画布」按钮中心
time.sleep(2.0)

seen = []


@ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
def cb2(hw, l):
    b = ctypes.create_unicode_buffer(80); u32.GetClassNameW(hw, b, 80)
    if u32.IsWindowVisible(hw):
        seen.append(b.value)
    return True


u32.EnumWindows(cb2, 0)
interesting = [c for c in seen if c in ("#32770", "SDL_app", "ApplicationFrameWindow")]
print("可见窗口类:", sorted(set(interesting)))
dlgs = []


@ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
def cb3(hw, l):
    b = ctypes.create_unicode_buffer(80); u32.GetClassNameW(hw, b, 80)
    t = ctypes.create_unicode_buffer(128); u32.GetWindowTextW(hw, t, 128)
    if b.value == "#32770" and u32.IsWindowVisible(hw):
        r = wt.RECT(); u32.GetWindowRect(hw, ctypes.byref(r))
        dlgs.append((hw, t.value, r.left, r.top, r.right - r.left, r.bottom - r.top))
    return True


u32.EnumWindows(cb3, 0)
print("原生框:", dlgs)
for hw, *_ in dlgs:
    u32.PostMessageW(hw, 0x0010, 0, 0)
time.sleep(0.8)
p.stdin.write(b"quit\n"); p.stdin.flush(); time.sleep(0.5)
p.kill(); log.close()
print("---- log ----")
print(open(logp, encoding="utf-8", errors="replace").read()[-700:])

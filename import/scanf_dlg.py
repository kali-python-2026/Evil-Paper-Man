import subprocess, time, os, ctypes, ctypes.wintypes as wt
from PIL import ImageGrab
EXE=r"D:\Evil Luce\x64\Release\Scanf.exe"; CP=r"D:\Evil Luce\x64\Release"; OUT=r"D:\Evil Luce\import"
u32=ctypes.WinDLL("user32")
def find_hwnd(pid):
    f=[]
    @ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
    def cb(h,l):
        p=wt.DWORD(); u32.GetWindowThreadProcessId(h,ctypes.byref(p))
        if p.value==pid and u32.IsWindowVisible(h): f.append(h)
        return True
    u32.EnumWindows(cb,0); return f[0] if f else None
log=open(os.path.join(OUT,"scanf_dlg.log"),"w",encoding="utf-8")
p=subprocess.Popen([EXE],cwd=CP,stderr=log,stdin=subprocess.PIPE); time.sleep(3.0)
h=find_hwnd(p.pid)
pt=wt.POINT(0,0); u32.ClientToScreen(h,ctypes.byref(pt))
u32.SetCursorPos(pt.x+230, pt.y+29); time.sleep(0.2)
u32.mouse_event(0x0002,0,0,0,0); time.sleep(0.06); u32.mouse_event(0x0004,0,0,0,0)
time.sleep(2.0)
sw=u32.GetSystemMetrics(0); sh=u32.GetSystemMetrics(1)
ImageGrab.grab(bbox=(0,0,sw,sh)).save(os.path.join(OUT,"ref_dialog.png"))
# 有对话框窗口吗
dlgs=[]
@ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
def cb2(hw,l):
    if u32.IsWindowVisible(hw):
        n=ctypes.create_unicode_buffer(128); u32.GetWindowTextW(hw,n,128)
        if "打开" in n.value or "Open" in n.value: dlgs.append(n.value)
    return True
u32.EnumWindows(cb2,0)
print("对话框窗口:", dlgs)
u32.keybd_event(0x1B,0,0,0); time.sleep(0.05); u32.keybd_event(0x1B,0,2,0)
time.sleep(0.6)
print("进程还在:", p.poll() is None)
p.kill(); log.close()
print(open(os.path.join(OUT,"scanf_dlg.log"),encoding="utf-8").read()[-300:])

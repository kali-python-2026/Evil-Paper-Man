import os, time, subprocess, ctypes, sys
from ctypes import wintypes
env = dict(os.environ); env.pop("LUCE_MENU_FULL", None)
subprocess.run(["taskkill","/F","/IM","Luce.exe"], capture_output=True)
time.sleep(2)
subprocess.Popen(["D:/Evil Luce/x64/Release/Luce.exe"], cwd="D:/Evil Luce/x64/Release", env=env,
                 stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
time.sleep(9)
u = ctypes.windll.user32; u.SetProcessDPIAware()
found=[]
EnumProc = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
def cb(h,l):
    n=u.GetWindowTextLengthW(h)
    if n:
        b=ctypes.create_unicode_buffer(n+1); u.GetWindowTextW(h,b,n+1)
        if b.value.startswith("Evil Luce") and u.IsWindowVisible(h): found.append(h)
    return True
u.EnumWindows(EnumProc(cb),0)
print("hwnd", found[:1])
h = found[0]
class RECT(ctypes.Structure): _fields_=[("l",ctypes.c_long),("t",ctypes.c_long),("r",ctypes.c_long),("b",ctypes.c_long)]
rc=RECT(); u.GetClientRect(h, ctypes.byref(rc)); p=wintypes.POINT(0,0); u.ClientToScreen(h, ctypes.byref(p))
side=min(rc.r/10.0, rc.b/6.0)*0.74
u.SetCursorPos(int(p.x+rc.r/10.0+side/2), int(p.y+rc.b/10.0+side/2))
print("client", rc.r, rc.b, "side", round(side,1))
time.sleep(2)
subprocess.run([sys.executable, r"D:\Evil Luce\import\shot.py", r"D:\Evil Luce\import\menu_720_hover.jpg"])

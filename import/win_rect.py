import ctypes, subprocess
from ctypes import wintypes
u32 = ctypes.WinDLL("user32", use_last_error=True)
pid = None
for line in subprocess.run(["tasklist","/FI","IMAGENAME eq Luce.exe","/FO","CSV","/NH"],capture_output=True,text=True).stdout.splitlines():
    parts=[p.strip('"') for p in line.split('","')]
    if parts and parts[0].strip('"').lower()=="luce.exe": pid=int(parts[1]); break
hwnd=None
def cb(h,_):
    global hwnd
    p=wintypes.DWORD(); u32.GetWindowThreadProcessId(h,ctypes.byref(p))
    if p.value==pid and u32.IsWindowVisible(h):
        buf=ctypes.create_unicode_buffer(512); u32.GetWindowTextW(h,buf,512)
        if buf.value: hwnd=h; return False
    return True
u32.EnumWindows(ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)(cb),0)
r=wintypes.RECT(); u32.GetWindowRect(hwnd, ctypes.byref(r))
c=wintypes.POINT(0,0); u32.ClientToScreen(hwnd, ctypes.byref(c))
print("window rect", r.left, r.top, r.right, r.bottom, "client origin", c.x, c.y)

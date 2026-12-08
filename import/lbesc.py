import ctypes, time
from PIL import ImageGrab
u=ctypes.windll.user32; u.SetProcessDPIAware()
h=None
EP=ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.c_void_p, ctypes.c_void_p)
def cb(w,l):
    global h
    if u.IsWindowVisible(w) and u.GetWindowTextLengthW(w):
        b=ctypes.create_unicode_buffer(256); u.GetWindowTextW(w,b,256)
        if "LastBreath" in b.value: h=w
    return True
u.EnumWindows(EP(cb),0)
u.ShowWindow(h,9); u.SetForegroundWindow(h); time.sleep(0.8)
u.keybd_event(0x1B,0,0,0); time.sleep(0.05); u.keybd_event(0x1B,0,2,0); time.sleep(2)
ImageGrab.grab().save(r"D:\Evil Luce\import\lb_after_esc.jpg", quality=90)
print("ok")

import ctypes, time
from ctypes import wintypes
from PIL import ImageGrab
u = ctypes.windll.user32; u.SetProcessDPIAware()

class MOUSEINPUT(ctypes.Structure):
    _fields_=[("dx",wintypes.LONG),("dy",wintypes.LONG),("mouseData",wintypes.DWORD),
              ("dwFlags",wintypes.DWORD),("time",wintypes.DWORD),("dwExtraInfo",ctypes.POINTER(ctypes.c_ulong))]
class INPUT(ctypes.Structure):
    _fields_=[("type",wintypes.DWORD),("mi",MOUSEINPUT)]

def send(flags, dx=0, dy=0):
    inp = INPUT(type=0)
    inp.mi = MOUSEINPUT(dx,dy,0,flags,0,None)
    return u.SendInput(1, ctypes.byref(inp), ctypes.sizeof(INPUT))

SW, SH = 1920, 1080
def move_abs(x,y):
    send(0x0001|0x8000, int(x*65535/SW), int(y*65535/SH))
def click_abs(x,y, wait=2.0):
    move_abs(x,y); time.sleep(0.25)
    send(0x0002); time.sleep(0.12); send(0x0004); time.sleep(wait)

click_abs(1600, 580, 3.0)
ImageGrab.grab().save(r"D:\Evil Luce\import\lb_sendinput.jpg", quality=90)
print("ok")

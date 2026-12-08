import ctypes, time
from PIL import ImageGrab
u=ctypes.windll.user32; u.SetProcessDPIAware()
def click(x,y,w=1.2):
    u.SetCursorPos(x,y); time.sleep(0.3)
    u.mouse_event(0x0002,0,0,0,0); time.sleep(0.05); u.mouse_event(0x0004,0,0,0,0); time.sleep(w)
click(1811,963,2.0)
click(1600,514,3.0)
ImageGrab.grab().save(r"D:\Evil Luce\import\lb_outfit3.jpg", quality=90)
print("ok")

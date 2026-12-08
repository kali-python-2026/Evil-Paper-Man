import ctypes, time
from PIL import ImageGrab
u=ctypes.windll.user32; u.SetProcessDPIAware()
u.keybd_event(0x1B,0,0,0); u.keybd_event(0x1B,0,0x0002,0); time.sleep(2)
u.SetCursorPos(1600, 515); time.sleep(0.3)
u.mouse_event(0x0002,0,0,0,0); time.sleep(0.05); u.mouse_event(0x0004,0,0,0,0); time.sleep(4)
ImageGrab.grab().save(r"D:\Evil Luce\import\lb_outfit2.jpg", quality=90)
print("ok")

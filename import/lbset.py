import ctypes, time
from PIL import ImageGrab
u=ctypes.windll.user32; u.SetProcessDPIAware()
u.SetCursorPos(1600, 640); time.sleep(0.3)
u.mouse_event(0x0002,0,0,0,0); time.sleep(0.06); u.mouse_event(0x0004,0,0,0,0); time.sleep(2.5)
ImageGrab.grab().save(r"D:\Evil Luce\import\lb_set.jpg", quality=90)
print("ok")

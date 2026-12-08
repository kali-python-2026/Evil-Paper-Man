import ctypes, time
from PIL import ImageGrab
u=ctypes.windll.user32; u.SetProcessDPIAware()
u.SetCursorPos(1620, 520); time.sleep(0.4)
u.mouse_event(0x0002,0,0,0,0); time.sleep(0.05)
u.mouse_event(0x0004,0,0,0,0); time.sleep(3)
ImageGrab.grab().save(r"D:\Evil Luce\import\lb_outfit.jpg", quality=90)
print("ok")

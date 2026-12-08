import ctypes, time
from PIL import ImageGrab
u=ctypes.windll.user32; u.SetProcessDPIAware()
u.SetCursorPos(1600, 523); time.sleep(1.2)
ImageGrab.grab().save(r"D:\Evil Luce\import\lb_hover.jpg", quality=90)
print("ok")

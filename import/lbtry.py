import ctypes, time
from PIL import ImageGrab
u=ctypes.windll.user32; u.SetProcessDPIAware()
u.SetCursorPos(1600, 580); time.sleep(0.4)
for _ in range(2):
    u.mouse_event(0x0002,0,0,0,0); time.sleep(0.08); u.mouse_event(0x0004,0,0,0,0); time.sleep(0.4)
time.sleep(3)
ImageGrab.grab().save(r"D:\Evil Luce\import\lb_try580.jpg", quality=90)
print("ok")

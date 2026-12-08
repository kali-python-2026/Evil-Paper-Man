import ctypes, sys
user32 = ctypes.windll.user32
x, y = int(sys.argv[1]), int(sys.argv[2])
# 找 Luce 主窗口（标题带实时占用数字，用前缀匹配）
found = []
def cb(h, _):
    buf = ctypes.create_unicode_buffer(256)
    user32.GetWindowTextW(h, buf, 256)
    if buf.value.startswith("Evil Luce") and user32.IsWindowVisible(h):
        found.append(h); return False
    return True
user32.EnumWindows(ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.c_void_p, ctypes.c_void_p)(cb), 0)
if not found:
    print("no window"); sys.exit(1)
h = found[0]
user32.ShowWindow(h, 5); user32.SetForegroundWindow(h)
class POINT(ctypes.Structure): _fields_ = [("x", ctypes.c_long), ("y", ctypes.c_long)]
p = POINT(0, 0); user32.ClientToScreen(h, ctypes.byref(p))
sx, sy = p.x + x, p.y + y
user32.SetCursorPos(sx, sy)
user32.mouse_event(0x0001, 0, 0, 0, 0)   # MOUSEEVENTF_MOVE，触发 WM_MOUSEMOVE
print("moved to client", x, y, "-> screen", sx, sy)

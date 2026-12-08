# -*- coding: utf-8 -*-
"""参考图验证：载入只显示不进导出、透明度可调、能卸下"""
import subprocess, time, os, ctypes, ctypes.wintypes as wt, collections
from PIL import Image, ImageGrab, ImageDraw

EXE = r"D:\Evil Luce\x64\Release\Scanf.exe"
CP  = r"D:\Evil Luce\x64\Release"
PARTS = os.path.join(CP, "OutPut", "parts")
OUT = r"D:\Evil Luce\import"
u32 = ctypes.WinDLL("user32")


def find_hwnd(pid):
    found = []
    @ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
    def cb(h, l):
        p = wt.DWORD(); u32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u32.IsWindowVisible(h): found.append(h)
        return True
    u32.EnumWindows(cb, 0)
    return found[0] if found else None


# 造一张 800x600 的参考图：亮黄底 + 深蓝十字 + 红框，方便一眼看出位置和透明度
ref = Image.new("RGB", (800, 600), (250, 235, 120))
d = ImageDraw.Draw(ref)
d.rectangle([0, 0, 799, 599], outline=(200, 40, 40), width=12)
d.line([400, 0, 400, 600], fill=(30, 60, 160), width=20)
d.line([0, 300, 800, 300], fill=(30, 60, 160), width=20)
d.ellipse([300, 200, 500, 400], outline=(20, 20, 20), width=10)
REF = os.path.join(OUT, "ref_test.png")
ref.save(REF)
print("参考图", REF, ref.size)

log = open(os.path.join(OUT, "scanf_ref.log"), "w", encoding="utf-8")
p = subprocess.Popen([EXE], cwd=CP, stderr=log, stdin=subprocess.PIPE)
time.sleep(3.0)
h = find_hwnd(p.pid)
wr = wt.RECT(); u32.GetWindowRect(h, ctypes.byref(wr))

def shot(name):
    f = os.path.join(OUT, name)
    ImageGrab.grab(bbox=(wr.left, wr.top, wr.right, wr.bottom)).save(f)
    print("截图", name)
    return f

def send(cmd, wait=0.7):
    p.stdin.write((cmd + "\n").encode("utf-8")); p.stdin.flush(); time.sleep(wait)

f0 = shot("ref_none.png")

send('open %s' % REF, 1.2)
f1 = shot("ref_on.png")

send("refalpha 100", 0.6)
f2 = shot("ref_full.png")

send("refalpha 15", 0.6)
f3 = shot("ref_low.png")

# 画个三角并导出，验证导出的 PNG 里没有参考图
send("tri", 0.3)
send("300 300 700 300 500 700", 0.5)
before = set(os.listdir(PARTS))
send("save", 1.5)
new = [f for f in os.listdir(PARTS) if f not in before]

send("unref", 0.8)
f4 = shot("ref_off.png")
p.kill(); log.close()

txt = open(os.path.join(OUT, "scanf_ref.log"), encoding="utf-8").read()
print("---- 日志 ----")
print("\n".join([l for l in txt.splitlines() if ("载图" in l or "保存" in l or "三角 #" in l)]))

if new:
    fp = os.path.join(PARTS, sorted(new)[-1])
    im = Image.open(fp).convert("RGBA")
    cnt = collections.Counter(list(im.getdata()))
    print("导出", os.path.basename(fp), im.size)
    print("颜色:", {c: n for c, n in cnt.items() if c[3] > 0})
    # 参考图区域中心（画布 500,300）在导出图里应该是透明的（三角没覆盖到那儿时）
    print("导出图 (500,300) 像素:", im.getpixel((500, 300)))
    print("导出图 (50,50) 像素:", im.getpixel((50, 50)))

# 亮度对比，确认透明度真的生效
for nm in ["ref_none.png", "ref_on.png", "ref_full.png", "ref_low.png", "ref_off.png"]:
    im = Image.open(os.path.join(OUT, nm)).convert("RGB")
    # 画布中心一小块（客户区 1382x928，画布居中 866x866 → 中心约 (691, 60+433)）
    box = (691 - 40 + 9, 60 + 433 - 40 + 32, 691 + 40 + 9, 60 + 433 + 40 + 32)
    patch = im.crop(box)
    px = list(patch.getdata())
    avg = tuple(sum(c[i] for c in px) // len(px) for i in range(3))
    print("%-16s 画布中心均色 %s" % (nm, avg))

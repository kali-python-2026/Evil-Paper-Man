"""补画前后对比：base | 只位移(破洞) | 补画+位移。同时报露底像素。"""
import numpy as np
from PIL import Image

BOX = (690, 320, 890, 660)
x0, y0, x1, y1 = BOX


def load(pre):
    return np.asarray(Image.open(rf"D:\Evil Luce\import\{pre}_0_front.png").convert("RGB")).astype(np.int16)


b, a, d = load("LCB"), load("LCC"), load("LCD")


def grass(m):
    r, g, bl = m[..., 0], m[..., 1], m[..., 2]
    return (g - r > 25) & (g - bl > 35) & (g > 100)


def sky(m):
    r, g, bl = m[..., 0], m[..., 1], m[..., 2]
    return (bl - r > 35) & (bl > 170)


sb = b[y0:y1, x0:x1]
H, W = sb.shape[:2]
yy, xx = np.mgrid[0:H, 0:W]
char = ~(grass(sb) | sky(sb))
roi = char & (xx >= 20) & (xx <= 170) & (yy >= 20) & (yy <= 330)

for name, m in [("只位移(未补)", a[y0:y1, x0:x1]), ("补画+位移", d[y0:y1, x0:x1])]:
    hole = roi & (grass(m) | sky(m))
    print(f"{name}: 露底 {int(hole.sum())} px")

panels = []
for tag, m in [("base", sb), ("shift-only", a[y0:y1, x0:x1]), ("patch+shift", d[y0:y1, x0:x1])]:
    im = Image.fromarray(np.clip(m, 0, 255).astype(np.uint8))
    panels.append(im.resize((im.width * 3, im.height * 3), Image.NEAREST))
w = sum(p.width for p in panels)
out = Image.new("RGB", (w, panels[0].height))
xx2 = 0
for p in panels:
    out.paste(p, (xx2, 0)); xx2 += p.width
out.save(r"D:\Evil Luce\import\LC_patch_tri.jpg", quality=94)
print("-> LC_patch_tri.jpg", out.size)


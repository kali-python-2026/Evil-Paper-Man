"""把"露底"像素标成品红，输出叠加图（base | 整臂 | 只移手）。"""
import numpy as np
from PIL import Image

BOX = (690, 320, 890, 660)
x0, y0, x1, y1 = BOX


def load(pre):
    return np.asarray(Image.open(rf"D:\Evil Luce\import\{pre}_0_front.png").convert("RGB")).astype(np.int16)


b, a1, a2 = load("LCB"), load("LCA"), load("LCC")


def grass(a):
    r, g, bl = a[..., 0], a[..., 1], a[..., 2]
    return (g > r + 12) & (g > bl + 20) & (g > 90)


def sky(a):
    r, g, bl = a[..., 0], a[..., 1], a[..., 2]
    return (bl > r + 8) & (bl > 150) & (g > 140)


sb = b[y0:y1, x0:x1]
char_b = ~(grass(sb) | sky(sb))
# 只留躯干附近，去掉框边缘的草/树噪声
yy, xx = np.mgrid[0:sb.shape[0], 0:sb.shape[1]]
roi = (xx > 20) & (xx < 165) & (yy > 20) & (yy < 320)
char_b &= roi

panels = []
for s in (sb, a1[y0:y1, x0:x1], a2[y0:y1, x0:x1]):
    lost = char_b & (grass(s) | sky(s))
    o = s.copy()
    o[lost] = (255, 40, 200)
    panels.append((o, int(lost.sum())))
    print("露底", int(lost.sum()))

imgs = []
for o, n in panels:
    im = Image.fromarray(np.clip(o, 0, 255).astype(np.uint8))
    imgs.append(im.resize((im.width * 3, im.height * 3), Image.NEAREST))
w = sum(i.width for i in imgs)
out = Image.new("RGB", (w, imgs[0].height))
x = 0
for i in imgs:
    out.paste(i, (x, 0)); x += i.width
out.save(r"D:\Evil Luce\import\LC_hand_hole.jpg", quality=94)
print("-> LC_hand_hole.jpg", out.size)

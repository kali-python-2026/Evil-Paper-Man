"""最终口径：最大连通洞 + 手盖在袍子上的面积。只统计躯干 ROI 内的像素。"""
import numpy as np
from PIL import Image
from collections import deque

BOX = (690, 320, 890, 660)
x0, y0, x1, y1 = BOX


def load(pre):
    return np.asarray(Image.open(rf"D:\Evil Luce\import\{pre}_0_front.png").convert("RGB")).astype(np.int16)


b, a1, a2 = load("LCB"), load("LCA"), load("LCC")
sb, s1, s2 = b[y0:y1, x0:x1], a1[y0:y1, x0:x1], a2[y0:y1, x0:x1]


def grass(a):
    r, g, bl = a[..., 0], a[..., 1], a[..., 2]
    return (g > r + 12) & (g > bl + 20) & (g > 90)


def sky(a):
    r, g, bl = a[..., 0], a[..., 1], a[..., 2]
    return (bl > r + 8) & (bl > 150) & (g > 140)


def robe(a):        # 红袍：暗红
    r, g, bl = a[..., 0], a[..., 1], a[..., 2]
    return (r > 90) & (r - bl > 45) & (g < 90)


def skin(a):        # 暖白皮肤
    r, g, bl = a[..., 0], a[..., 1], a[..., 2]
    return (r > 195) & (g > 180) & (bl > 145) & (r - bl >= 10)


char_b = ~(grass(sb) | sky(sb))
H, W = sb.shape[:2]
yy, xx = np.mgrid[0:H, 0:W]
roi = (xx >= 20) & (xx <= 170) & (yy >= 20) & (yy <= 330) & char_b


def biggest_blob(m):
    seen = np.zeros_like(m, bool)
    best = 0
    for y in range(m.shape[0]):
        for x in range(m.shape[1]):
            if m[y, x] and not seen[y, x]:
                q = deque([(y, x)]); seen[y, x] = True; n = 0
                while q:
                    cy, cx = q.popleft(); n += 1
                    for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                        ny, nx = cy + dy, cx + dx
                        if 0 <= ny < m.shape[0] and 0 <= nx < m.shape[1] and m[ny, nx] and not seen[ny, nx]:
                            seen[ny, nx] = True; q.append((ny, nx))
                best = max(best, n)
    return best


print("她可见像素(base, ROI 内):", int(roi.sum()))
for name, s, dxy in [("整臂 +14,-18", s1, "14×0.625=8.8 / 18×0.625=11.3 屏幕px"),
                     ("只移手 +20,-26", s2, "20×0.625=12.5 / 26×0.625=16.3 屏幕px")]:
    hole = roi & (grass(s) | sky(s))
    over = roi & ~hole & robe(sb) & skin(s)       # 原来是红袍，现在成了皮肤色
    print(f"\n{name}  (位移 {dxy})")
    print(f"   露底总 {int(hole.sum())} px，最大连通洞 {biggest_blob(hole)} px"
          f" = 她可见面积的 {100*best_ratio:.1f}%" if False else
          f"   露底总 {int(hole.sum())} px，最大连通洞 {biggest_blob(hole)} px")
    print(f"   手压到红袍上 {int(over.sum())} px")

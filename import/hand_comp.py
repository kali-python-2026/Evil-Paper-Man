"""view2 格里按连通域拆"暖白皮肤"色块，列出每块的 bbox/面积，用来定位手臂（手）。
用法: python hand_comp.py
"""
import numpy as np
from PIL import Image
from collections import deque

p = r"D:\Evil Luce\x64\Release\textures\sdf_char_final.png"
im = Image.open(p).convert("RGBA")
a = np.asarray(im).astype(np.int16)
CW, CH = im.width // 2, im.height // 2
cx, cy = 0, 1                                     # view2 = 90° 侧身
c = a[cy * CH:(cy + 1) * CH, cx * CW:(cx + 1) * CW]
R, G, B, A = c[..., 0], c[..., 1], c[..., 2], c[..., 3]

warm = (A > 128) & (R > 195) & (B > 145) & ((R - B) >= 12) & (G > 180)
H, W = warm.shape
lab = np.zeros((H, W), np.int32)
cur = 0
comps = []
for y0 in range(H):
    for x0 in range(W):
        if warm[y0, x0] and lab[y0, x0] == 0:
            cur += 1
            q = deque([(y0, x0)]); lab[y0, x0] = cur
            n = 0; ys = []; xs = []
            while q:
                y, x = q.popleft(); n += 1; ys.append(y); xs.append(x)
                for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    ny, nx = y + dy, x + dx
                    if 0 <= ny < H and 0 <= nx < W and warm[ny, nx] and lab[ny, nx] == 0:
                        lab[ny, nx] = cur; q.append((ny, nx))
            comps.append((n, min(xs), min(ys), max(xs), max(ys), cur))

comps.sort(reverse=True)
print("view2 暖白连通域（按面积）：")
for n, x0, y0, x1, y1, idx in comps[:12]:
    print(f"  #{idx:3d} 面积 {n:5d}  bbox x[{x0},{x1}] y[{y0},{y1}]  宽{x1-x0+1} 高{y1-y0+1}")

# 存一张标号图（每块一个纯色），方便肉眼对位置
rng = np.random.default_rng(7)
palette = rng.integers(60, 255, (cur + 1, 3)).astype(np.uint8)
vis = np.zeros((H, W, 3), np.uint8)
for n, x0, y0, x1, y1, idx in comps[:40]:
    vis[lab == idx] = palette[idx]
Image.fromarray(vis).save(r"D:\Evil Luce\import\hand_comps.png")
print("标号图 -> hand_comps.png")

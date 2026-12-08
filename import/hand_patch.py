"""补画层：把手/臂从图集里抹掉，用"最近邻色扩张"填上，输出
  1) 给美术的范围底图（补画区描边 + 半透明品红）
  2) 程序补完的效果图（临时占位，接缝要美术修）
  3) 一版可直接进引擎的图集：补完 + 手挪到新位置（sdf_char_final_hand.png）
用法: python hand_patch.py <dx> <dy>
"""
import sys
import numpy as np
from PIL import Image
from collections import deque

DX = int(sys.argv[1]) if len(sys.argv) > 1 else 20
DY = int(sys.argv[2]) if len(sys.argv) > 2 else -26

SRC = r"D:\Evil Luce\x64\Release\textures\sdf_char_final.png"
DST = r"D:\Evil Luce\x64\Release\textures\sdf_char_final_hand.png"

im = Image.open(SRC).convert("RGBA")
a = np.asarray(im).astype(np.int16).copy()
CW, CH = im.width // 2, im.height // 2
OX, OY = 0, CH
cell = a[OY:OY + CH, OX:OX + CW]
R, G, B, A = cell[..., 0], cell[..., 1], cell[..., 2], cell[..., 3]
A0 = A.copy()
H, W = A.shape


def dilate(m, n=3):
    out = m.copy()
    for _ in range(n):
        g = out.copy()
        g[1:, :] |= out[:-1, :]; g[:-1, :] |= out[1:, :]
        g[:, 1:] |= out[:, :-1]; g[:, :-1] |= out[:, 1:]
        out = g
    return out


# ---- 1. 手臂 mask（和 hand_shift.py 同一套判据）----
warm = (A > 128) & (R > 195) & (B > 145) & ((R - B) >= 12) & (G > 180)
lab = np.zeros((H, W), np.int32); cur = 0; picked = None
for y0 in range(H):
    for x0 in range(W):
        if warm[y0, x0] and lab[y0, x0] == 0:
            cur += 1; q = deque([(y0, x0)]); lab[y0, x0] = cur; pts = []
            while q:
                y, x = q.popleft(); pts.append((y, x))
                for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    ny, nx = y + dy, x + dx
                    if 0 <= ny < H and 0 <= nx < W and warm[ny, nx] and lab[ny, nx] == 0:
                        lab[ny, nx] = cur; q.append((ny, nx))
            if len(pts) > 800 and min(p[0] for p in pts) < 185:
                if picked is None or len(pts) > picked[0]:
                    picked = (len(pts), cur)
core = lab == picked[1]
red = (R > 100) & (R - B > 55) & (G < 100)
arm = dilate(core, 3) & (A > 16) & ~red
print("手臂 mask", int(arm.sum()), "px")

# ---- 2. 抹掉手臂，用最近邻色扩张填 ----
work = cell.copy().astype(np.int16)
work[arm] = 0
alpha = work[..., 3]
lum = 0.2126 * work[..., 0] + 0.7152 * work[..., 1] + 0.0722 * work[..., 2]
seed_ok = (alpha > 16) & (lum >= 55)          # 墨线不当种子，避免糊成一团黑

filled = work.copy()
unk = arm.copy()
dist = np.full((H, W), -1, np.int32)
q = deque()
for y in range(H):
    for x in range(W):
        if unk[y, x]:
            # 邻域里有可用种子就把颜色抄过来
            best = None
            for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                ny, nx = y + dy, x + dx
                if 0 <= ny < H and 0 <= nx < W and seed_ok[ny, nx]:
                    best = (ny, nx); break
            if best is not None:
                dist[y, x] = 1
                filled[y, x] = work[best[0], best[1]]
                q.append((y, x))
step = 1
while q:
    step += 1
    nxt = deque()
    while q:
        y, x = q.popleft()
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            ny, nx = y + dy, x + dx
            if 0 <= ny < H and 0 <= nx < W and arm[ny, nx] and dist[ny, nx] == -1:
                dist[ny, nx] = step
                filled[ny, nx] = filled[y, x]
                nxt.append((ny, nx))
    q = nxt
left = int((arm & (dist == -1)).sum())
print("填完，未覆盖", left, "px（这些贴着轮廓外，必须画新轮廓）")

# ---- 3. 给美术的范围底图：原图压暗 + 补画区品红半透明 + 青色描边 ----
base = cell[..., :3].copy()
dim = (base * 0.55 + 60).astype(np.int16)
hint = dim.copy()
hint[arm] = (0.45 * dim[arm] + 0.55 * np.array([255, 40, 200])).astype(np.int16)
edge = dilate(arm, 1) & ~arm
hint[edge] = (0, 255, 220)
Image.fromarray(np.clip(hint, 0, 255).astype(np.uint8)).resize(
    (W * 3, H * 3), Image.NEAREST).save(r"D:\Evil Luce\import\hand_patch_base.png")
print("范围底图 -> hand_patch_base.png")

# ---- 4. 程序补完效果（手仍然原位，但已被抹掉 → 这块现在是补色）----
prev = filled.copy()
prev[arm] = filled[arm]
Image.fromarray(np.clip(prev, 0, 255).astype(np.uint8)).resize(
    (W * 3, H * 3), Image.NEAREST).save(r"D:\Evil Luce\import\hand_patch_fill.png")
print("补完预览 -> hand_patch_fill.png")

# ---- 5. 组一版进引擎的图集：补完 + 手挪到新位置 ----
out = filled.copy()
src_px = cell[arm]
ys, xs = np.where(arm)
ny_, nx_ = ys + DY, xs + DX
keep = (ny_ >= 0) & (ny_ < H) & (nx_ >= 0) & (nx_ < W)
for i in np.where(keep)[0]:
    y, x = ny_[i], nx_[i]
    s = src_px[i]
    if s[3] >= 8:
        out[y, x] = s
a[OY:OY + CH, OX:OX + CW] = out
Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "RGBA").save(DST)
print("写出", DST)

# ---- 6. 每块补画区的账 ----
print("\n补画区按连通块（只列面积>20）：")
seen = np.zeros_like(arm, bool)
rows = []
for y in range(H):
    for x in range(W):
        if arm[y, x] and not seen[y, x]:
            qq = deque([(y, x)]); seen[y, x] = True; pts = []
            while qq:
                cy, cx = qq.popleft(); pts.append((cy, cx))
                for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    nyy, nxx = cy + dy, cx + dx
                    if 0 <= nyy < H and 0 <= nxx < W and arm[nyy, nxx] and not seen[nyy, nxx]:
                        seen[nyy, nxx] = True; qq.append((nyy, nxx))
            if len(pts) > 20:
                ys2 = [p[0] for p in pts]; xs2 = [p[1] for p in pts]
                rows.append((len(pts), min(xs2), min(ys2), max(xs2), max(ys2)))
rows.sort(reverse=True)
# 邻接色：每块周边的非补画像素主色
for n, x0, y0, x1, y1 in rows:
    print(f"  {n:5d} px  bbox x[{x0},{x1}] y[{y0},{y1}]  "
          f"≈{n*0.625**2:6.0f} 屏幕 px")
print("\n需要画新轮廓的补画像素", left, "px")


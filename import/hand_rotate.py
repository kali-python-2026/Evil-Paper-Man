"""刚性旋转试排（剪纸/皮影式）：先把手臂/手的足迹用"最近邻色"补掉（代表美术补画），
再把旋转后的手臂或手贴回去。这样剩下的只有接缝，而不是黑洞。
用法: python hand_rotate.py <角度deg> <arm|hand> [none|skin|band]
  arm  = 绕肩点整体摆臂（腕点=臂顶）
  hand = 绕腕点摆手
"""
import sys
import numpy as np
from PIL import Image, ImageDraw
from collections import deque

ANG = float(sys.argv[1]) if len(sys.argv) > 1 else 25.0
PART = sys.argv[2] if len(sys.argv) > 2 else "arm"
COVER = sys.argv[3] if len(sys.argv) > 3 else "none"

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


# ---- 手臂 mask ----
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

# ---- 枢轴 ----
if PART == "arm":
    ys, xs = np.where(arm)
    top = ys.min()
    PX = float(xs[ys <= top + 6].mean()); PY = float(top + 6)
    moving = arm
else:
    widths = []
    for y in range(170, 236):
        xr = np.where(arm[y])[0]
        widths.append((y, (xr.max() - xr.min() + 1) if len(xr) else 999))
    sm = [(y, np.mean([w for yy, w in widths if abs(yy - y) <= 3])) for y, w in widths]
    YW = min(sm, key=lambda t: t[1])[0]
    xr = np.where(arm[YW])[0]
    PX = float(xr.mean()); PY = float(YW)
    moving = arm & (np.arange(H)[:, None] >= YW)
print(f"PART={PART}  枢轴=({PX:.0f},{PY:.0f})  动件 {int(moving.sum())} px")

# ---- 1) 补画：把动件的足迹用最近邻色填掉（代表美术补画） ----
work = cell.copy()
work[moving] = 0
alpha = work[..., 3]
lum = 0.2126 * work[..., 0] + 0.7152 * work[..., 1] + 0.0722 * work[..., 2]
seed_ok = (alpha > 16) & (lum >= 55)
filled = work.copy()
dist = np.full((H, W), -1, np.int32)
q = deque()
for y in range(H):
    for x in range(W):
        if moving[y, x]:
            for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                ny, nx = y + dy, x + dx
                if 0 <= ny < H and 0 <= nx < W and seed_ok[ny, nx]:
                    dist[y, x] = 1; filled[y, x] = work[ny, nx]; q.append((y, x)); break
step = 1
while q:
    step += 1; nxt = deque()
    while q:
        y, x = q.popleft()
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            ny, nx = y + dy, x + dx
            if 0 <= ny < H and 0 <= nx < W and moving[ny, nx] and dist[ny, nx] == -1:
                dist[ny, nx] = step; filled[ny, nx] = filled[y, x]; nxt.append((ny, nx))
    q = nxt

# ---- 2) 旋转动件并贴回 ----
piece = Image.fromarray(np.clip(np.where(moving[..., None], cell, 0), 0, 255).astype(np.uint8), "RGBA")
rot = piece.rotate(ANG, center=(PX, PY), resample=Image.BICUBIC, fillcolor=(0, 0, 0, 0))
comp = Image.fromarray(np.clip(filled, 0, 255).astype(np.uint8), "RGBA")
comp = Image.alpha_composite(comp, rot)

# ---- 3) 关节遮挡件 ----
RAD = (np.where(arm[int(PY)])[0].max() - np.where(arm[int(PY)])[0].min() + 1) / 2.0 + 3.0
d = ImageDraw.Draw(comp)
skin = (253, 234, 223)
if COVER == "skin":
    d.ellipse([PX - RAD, PY - RAD, PX + RAD, PY + RAD], fill=skin + (255,), outline=(18, 14, 26, 255), width=2)
elif COVER == "band":
    bw, bh = RAD * 2.4, RAD * 1.5
    d.rounded_rectangle([PX - bw / 2, PY - bh / 2, PX + bw / 2, PY + bh / 2], radius=bh / 3,
                        fill=(140, 26, 38, 255), outline=(18, 14, 26, 255), width=2)
    d.rounded_rectangle([PX - bw / 2 + 3, PY - bh / 2 + 3, PX + bw / 2 - 3, PY + bh / 2 - 3],
                        radius=bh / 4, outline=(196, 160, 70, 255), width=1)

res = np.asarray(comp).astype(np.int16)
hole = (A0 > 16) & (res[..., 3] <= 16)
print(f"角度 {ANG}°  遮挡 {COVER}：原轮廓内露背景 {int(hole.sum())} 格 px")

a[OY:OY + CH, OX:OX + CW] = res
Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "RGBA").save(DST)

bg = Image.new("RGBA", comp.size, (26, 26, 34, 255))
bg.alpha_composite(comp)
bg.convert("RGB").resize((W * 3, H * 3), Image.NEAREST).save(
    rf"D:\Evil Luce\import\rot_{PART}_{int(ANG)}_{COVER}.png")
print(f"预览 -> rot_{PART}_{int(ANG)}_{COVER}.png")

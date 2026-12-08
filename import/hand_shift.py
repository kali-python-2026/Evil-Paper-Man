"""静态位移测试：把 view2 里的"手臂+手"整块切出来，平移到新位置，原位置留洞。
输出 textures/sdf_char_final_hand.png（3 格布局不变，只改 view2），外加一张标出洞的调试图。
用法: python hand_shift.py <dx> <dy>      # 单位=格像素（480 px = 身高 1.70 m）
"""
import sys
import numpy as np
from PIL import Image
from collections import deque

DX = int(sys.argv[1]) if len(sys.argv) > 1 else 14
DY = int(sys.argv[2]) if len(sys.argv) > 2 else -18

SRC = r"D:\Evil Luce\x64\Release\textures\sdf_char_final.png"
DST = r"D:\Evil Luce\x64\Release\textures\sdf_char_final_hand.png"

im = Image.open(SRC).convert("RGBA")
a = np.asarray(im).astype(np.int16).copy()
CW, CH = im.width // 2, im.height // 2
OX, OY = 0, CH                      # view2 格的左上角（图集坐标）
c = a[OY:OY + CH, OX:OX + CW]
R, G, B, A = c[..., 0], c[..., 1], c[..., 2], c[..., 3]
A0 = A.copy()                       # c 是 a 的视图，后面写回会改 A，先把原始 alpha 存一份

# 1) 暖白皮肤连通域，挑"上臂+手"那一块：面积够大、起点够高、不靠右
warm = (A > 128) & (R > 195) & (B > 145) & ((R - B) >= 12) & (G > 180)
H, W = warm.shape
lab = np.zeros((H, W), np.int32)
cur = 0
picked = None
for y0 in range(H):
    for x0 in range(W):
        if warm[y0, x0] and lab[y0, x0] == 0:
            cur += 1
            q = deque([(y0, x0)]); lab[y0, x0] = cur
            pts = []
            while q:
                y, x = q.popleft(); pts.append((y, x))
                for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    ny, nx = y + dy, x + dx
                    if 0 <= ny < H and 0 <= nx < W and warm[ny, nx] and lab[ny, nx] == 0:
                        lab[ny, nx] = cur; q.append((ny, nx))
            if len(pts) > 800 and min(p[0] for p in pts) < 185:
                if picked is None or len(pts) > picked[0]:
                    picked = (len(pts), cur)
print("选中连通域：面积", picked[0], " id", picked[1])
core = lab == picked[1]
if len(sys.argv) > 3 and sys.argv[3] == 'hand':
    core = core & (np.arange(H)[:, None] >= 195)   # 只切腕以下，撕裂就发生在腕口

# 2) 把墨线/AA 边缘一起带走：膨胀 3px，但不吃红袍（红袍要留下来，洞才真实）
def dilate(m, n=3):
    out = m.copy()
    for _ in range(n):
        g = out.copy()
        g[1:, :] |= out[:-1, :]; g[:-1, :] |= out[1:, :]
        g[:, 1:] |= out[:, :-1]; g[:, :-1] |= out[:, 1:]
        out = g
    return out
red = (R > 100) & (R - B > 55) & (G < 100)
cut = dilate(core, 3) & (A > 16) & ~red
print("切出像素", int(cut.sum()), f"（栅格 {W}x{H}，身高 480 px）")

# 3) 挖洞 + 平移粘贴（source-over）
body = c.copy()
src_px = body[cut]
body[cut] = 0
ys, xs = np.where(cut)
ny_, nx_ = ys + DY, xs + DX
keep = (ny_ >= 0) & (ny_ < H) & (nx_ >= 0) & (nx_ < W)
for i in np.where(keep)[0]:
    y, x = ny_[i], nx_[i]
    s = src_px[i]
    if s[3] < 8:
        continue
    body[y, x] = s if s[3] >= 250 else s          # 直接覆盖，纯色块不需要混合
a[OY:OY + CH, OX:OX + CW] = body
Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "RGBA").save(DST)
print("写出", DST)

# 4) 洞的账：洞口多少像素、多少紧挨红袍（可补画）versus 挨着轮廓外（必须画新美术）
hole = (A0 > 128) & (body[..., 3] <= 128)
redd = dilate(red, 2)
edge_out = dilate(~(A0 > 128), 2)          # 原来的轮廓外
print(f"洞 {int(hole.sum())} px  其中贴着红袍 {int((hole & redd).sum())} px"
      f"  贴着轮廓外 {int((hole & edge_out).sum())} px")
print(f"屏幕换算：身高 480 px ≈ 1.70 m，玻璃上 1 格像素 ≈ 0.625 屏幕像素（本机机位）")

# 5) 调试图：洞=品红，移过去的手=青
vis = np.zeros((H, W, 3), np.uint8)
vis[A0 > 128] = body[A0 > 128][:, :3]
vis[hole] = (255, 0, 200)
moved = np.zeros_like(hole)
moved[ny_[keep], nx_[keep]] = True
vis[moved & ~hole] = (0, 255, 220)
Image.fromarray(vis).resize((W * 2, H * 2), Image.NEAREST).save(
    rf"D:\Evil Luce\import\hand_hole_dx{DX}_dy{DY}.png")
print("调试图 -> hand_hole_dx%d_dy%d.png" % (DX, DY))



"""方向二 v2（修正版）：脸区按「区域级纯色 + 3 档 ramp」重建，看代价。"""
from PIL import Image
import numpy as np

P = r"D:\Evil Luce\x64\Release\textures\yae_atlas.png"
a = np.array(Image.open(P).convert("RGBA")).astype(np.float32)
rgb = a[:, :, :3] / 255.0

def to_lin(c):
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)

def to_srgb(c):
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * np.clip(c, 0, 1) ** (1 / 2.4) - 0.055)

lin = to_lin(rgb)
L = 0.2126 * lin[:, :, 0] + 0.7152 * lin[:, :, 1] + 0.0722 * lin[:, :, 2]

# 脸圆盘：中心 (540,470) 半径 380，排除睫毛/描边那种近黑像素
yy, xx = np.mgrid[0:1024, 0:1024]
disk = ((yy - 470) ** 2 + (xx - 540) ** 2 < 380 ** 2) & (L[:1024, :1024] > 0.02)
print(f"脸盘 px {disk.sum()}  L p5/50/95 = "
      f"{np.percentile(L[:1024,:1024][disk],5):.3f}/{np.percentile(L[:1024,:1024][disk],50):.3f}/"
      f"{np.percentile(L[:1024,:1024][disk],95):.3f}")

Ls = L[:1024, :1024][disk]
pureL = np.percentile(Ls, 95)
s = np.clip(L[:1024, :1024] / pureL, 0, 1.6)
for t in (0.85, 0.7, 0.55, 0.4):
    print(f"  盘内 s<{t:.2f}: {(s[disk] < t).mean()*100:5.1f}%")

pure_rgb = np.percentile(lin[:1024, :1024][disk], 95, axis=0)
ramp = np.where(s > 0.62, 1.0, np.where(s > 0.35, 0.80, 0.60)).astype(np.float32)
rec = lin.copy()
rec[:1024, :1024] = pure_rgb[None, None, :] * ramp[..., None]

def lab(img):
    mm = img.reshape(-1, 3)
    X = mm @ np.array([0.4124, 0.3576, 0.1805])
    Y = mm @ np.array([0.2126, 0.7152, 0.0722])
    Z = mm @ np.array([0.0193, 0.1192, 0.9505])
    f = lambda t: np.where(t > 0.008856, np.cbrt(t), 7.787 * t + 16 / 116)
    fx, fy, fz = f(X / 0.95047), f(Y), f(Z / 1.08883)
    return np.stack([116 * fy - 16, 500 * (fx - fy), 200 * (fy - fz)], 1)

v = disk.ravel()
A = to_srgb(lin[:1024, :1024]).reshape(-1, 3)[v]
B = to_srgb(np.clip(rec[:1024, :1024], 0, 1)).reshape(-1, 3)[v]
e = lab(A) - lab(B)
dE = np.sqrt((e ** 2).sum(1))
print(f"重建 ΔE 中位 {np.median(dE):.1f}  p90 {np.percentile(dE,90):.1f}  ΔE>10 占 {(dE>10).mean()*100:.0f}%"
      f"  ΔE>20 占 {(dE>20).mean()*100:.0f}%")

def to8(x): return (np.clip(to_srgb(np.clip(x, 0, 1)), 0, 1) * 255).astype(np.uint8)
box = (140, 90, 950, 900)
o = to8(lin[box[0]:box[2], box[1]:box[3]])
r = to8(rec[box[0]:box[2], box[1]:box[3]])
row = np.concatenate([o, np.full((o.shape[0], 8, 3), 255, np.uint8), r], 1)
Image.fromarray(row).resize((row.shape[1] * 6 // 10, row.shape[0] * 6 // 10)).save(r"D:\Evil Luce\import\atlas_face_island.png")
print("拼图 -> atlas_face_island.png（左 原图 / 右 区域纯色×3档 ramp）")

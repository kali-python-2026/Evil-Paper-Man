"""A 版重做 2：把"大尺度明暗"换成"区域平均亮度"，细节（眼、唇、花纹、褶皱线）保留。
关键：整体平均亮度不变，避免进引擎后过曝。"""
from PIL import Image
import numpy as np

SRC = r"D:\Evil Luce\x64\Release\textures\yae_atlas.png"
OUT = r"D:\Evil Luce\x64\Release\textures\yae_atlas_flat.png"

a = np.array(Image.open(SRC).convert("RGBA")).astype(np.float32)
rgb = a[:, :, :3] / 255.0
al = a[:, :, 3]
H, W = al.shape

def to_lin(c):
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)

def to_srgb(c):
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * np.clip(c, 0, 1) ** (1 / 2.4) - 0.055)

lin = to_lin(rgb)
L = 0.2126 * lin[:, :, 0] + 0.7152 * lin[:, :, 1] + 0.0722 * lin[:, :, 2]

def boxblur(x, r):
    k = 2 * r + 1
    c = np.cumsum(np.pad(x, ((0, 0), (r + 1, r)), mode="edge"), axis=1)
    x = (c[:, k:] - c[:, :-k]) / k
    c = np.cumsum(np.pad(x, ((r + 1, r), (0, 0)), mode="edge"), axis=0)
    return (c[k:, :] - c[:-k, :]) / k

I = boxblur(L, 40)                                   # 局部亮度（含烘死的明暗）
detail = np.clip(L / np.maximum(I, 1e-3), 0.35, 1.9)  # 细节比：眼/唇/线 < 1，高光棱 > 1
small = np.array(Image.fromarray(I).resize((128, 128), Image.BOX))
K = np.array(Image.fromarray(boxblur(small, 6)).resize((W, H), Image.BICUBIC))   # 区域平均亮度
K = np.maximum(K, 1e-3)

Lnew = detail * K
Lnew *= L.mean() / max(np.mean(Lnew), 1e-4)          # 均值对齐原图，防过曝
scale = Lnew / np.maximum(L, 1e-4)
mx = np.maximum(lin.max(axis=2), 1e-4)
scale = np.minimum(scale, 0.98 / mx)                 # 等比缩放，保色相
out = np.clip(lin * scale[..., None], 0, 1)

Image.fromarray(np.dstack([to_srgb(out) * 255, al]).astype(np.uint8), "RGBA").save(OUT)
Ln = 0.2126 * out[:, :, 0] + 0.7152 * out[:, :, 1] + 0.0722 * out[:, :, 2]
print(f"L 均值 {L.mean():.3f} -> {Ln.mean():.3f}   std {L.std():.3f} -> {Ln.std():.3f}  "
      f"p99 {np.percentile(Ln,99):.3f}")

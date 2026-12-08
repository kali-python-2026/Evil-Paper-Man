"""三列数值：原贴图 / 纯色+硬 / 纯色+NPR，在同机位同框内量亮度与细节量。"""
from PIL import Image
import numpy as np

BOX = (930, 335, 1110, 665)          # 角色框
REGIONS = {
    "脸":      (965, 375, 1010, 415),
    "白裙":    (985, 470, 1055, 560),
    "红摆":    (960, 520, 1000, 600),
    "薄纱袖":  (1008, 415, 1075, 470),
}

def load(p):
    return np.array(Image.open(p).convert("RGB")).astype(np.float32) / 255.0

def lum(x):
    return 0.2126 * x[..., 0] + 0.7152 * x[..., 1] + 0.0722 * x[..., 2]

cols = {
    "原贴图+硬": r"D:\Evil Luce\import\MG_0_front_off.png",
    "纯色+硬":   r"D:\Evil Luce\import\FL2_0_front_off.png",
    "纯色+NPR":  r"D:\Evil Luce\import\FL2_0_front_on.png",
}
imgs = {k: lum(load(v)) for k, v in cols.items()}
bg = lum(load(r"D:\Evil Luce\import\MG_0_front_off.png"))

# 角色掩码：前景与背景差（背景用同帧远景草地/天空不可靠，改用饱和度+亮度粗判）
ref = np.array(Image.open(cols["原贴图+硬"]).convert("RGB")).astype(np.float32) / 255.0
sat = ref.max(axis=2) - ref.min(axis=2)
mask = np.zeros_like(bg, bool)
x0, y0, x1, y1 = BOX
sub = sat[y0:y1, x0:x1]
mask[y0:y1, x0:x1] = (sub > 0.06) | (lum(ref)[y0:y1, x0:x1] > 0.72)
print(f"掩码像素 {mask.sum()}")

print(f"{'区域':<8}{'列':<12}{'L均值':>8}{'L标准差':>9}{'>0.97占比':>10}")
for name, (x, y, x2, y2) in REGIONS.items():
    for k, L in imgs.items():
        p = L[y:y2, x:x2]
        print(f"{name:<8}{k:<12}{p.mean():>8.3f}{p.std():>9.3f}{(p>0.97).mean():>10.1%}")
for k, L in imgs.items():
    p = L[mask]
    print(f"{'整角色':<8}{k:<12}{p.mean():>8.3f}{p.std():>9.3f}{(p>0.97).mean():>10.1%}")

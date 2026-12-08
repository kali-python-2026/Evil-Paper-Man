"""生成 yae_ramp.png：1D ramp 图集，横轴 = N·L（0..1），纵轴 8 行。
行 0..3 = 精确复刻现有解析式（三阶 0.28/0.64/1.00、floor 0.42、统一冷偏），用来证明"换贴图无损"；
行 4..7 = 作者版：四阶（边界 0.22/0.50/0.78、过渡更紧）+ 分区色相（脸偏暖、白裙偏冷、红发偏品红）。
采样 (u = N·L, v = 行中心)，UNORM 纹理，值直接是乘在 baseC 上的系数；阴影因子在 shader 里再乘。"""
from PIL import Image
import numpy as np

W, H = 256, 8
COOL = np.array([0.96, 0.96, 1.05])
WHITE = np.array([1.0, 1.0, 1.0])

# 分区行：0=左上(颜) 1=右上(体/深色布) 2=左下(髪/红裙) 3=右下(肌)
REGION_TINT = {
    0: np.array([1.00, 0.86, 0.90]),   # 脸：暗部暖红
    1: np.array([0.92, 0.96, 1.12]),   # 体：白裙/冷布，暗部偏冷
    2: np.array([1.08, 0.86, 0.98]),   # 髪：粉红发，暗部偏品红
    3: np.array([1.00, 0.90, 0.92]),   # 肌：同脸一族，略淡
}


def smoothstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0, 1)
    return t * t * (3 - 2 * t)


def norm_lum(c):
    return c / (0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2])


nl = (np.arange(W) + 0.5) / W

# ---- 旧解析式：floor 0.42 + 三阶 0.28/0.64/1.00，过渡 0.07 ----
b1 = smoothstep(0.23, 0.37, nl); b2 = smoothstep(0.55, 0.69, nl)
ramp = 0.28 + 0.36 * b1 + 0.36 * b2
s = 1.4 * ramp
tint_old = COOL[None, :] * (1 - np.clip(s, 0, 1))[:, None] + WHITE * np.clip(s, 0, 1)[:, None]
old_mult = tint_old * (0.42 + 0.58 * ramp)[:, None]

# ---- 作者版：四阶 0.22/0.50/0.78，过渡 0.035 更紧；floor 0.34 ----
c1 = smoothstep(0.185, 0.255, nl); c2 = smoothstep(0.465, 0.535, nl); c3 = smoothstep(0.745, 0.815, nl)
ramp4 = 0.22 + 0.26 * c1 + 0.26 * c2 + 0.26 * c3
s4 = 1.2 * ramp4
img = np.zeros((H, W, 4), np.float32)
img[..., 3] = 1.0
for q in range(4):
    img[q, :, :3] = old_mult
    tint_new = norm_lum(REGION_TINT[q])[None, :] * (1 - np.clip(s4, 0, 1))[:, None] \
             + WHITE * np.clip(s4, 0, 1)[:, None]
    img[4 + q, :, :3] = tint_new * (0.34 + 0.66 * ramp4)[:, None]

img = np.clip(img, 0, 1)
Image.fromarray((img * 255 + 0.5).astype(np.uint8), "RGBA").save(
    r"D:\Evil Luce\x64\Release\textures\yae_ramp.png")

for name, arr in [("旧", old_mult), ("四阶", img[4, :, :3])]:
    print(name, " nl=0.1", arr[int(0.1 * W)].round(3), " 0.30", arr[int(0.30 * W)].round(3),
          " 0.62", arr[int(0.62 * W)].round(3), " 0.95", arr[int(0.95 * W)].round(3))
print("写出 textures\\yae_ramp.png", W, "x", H)

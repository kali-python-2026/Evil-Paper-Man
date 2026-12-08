"""方向二：把脸/头发按「纯色 × 3 档 toon ramp」重建，看和原图差多少。"""
from PIL import Image
import numpy as np

P = r"D:\Evil Luce\x64\Release\textures\yae_atlas.png"
a = np.array(Image.open(P).convert("RGBA")).astype(np.float32)
rgb = a[:, :, :3] / 255.0
alpha = a[:, :, 3] / 255.0
print("alpha 分位 0/50/100:", alpha.min(), np.median(alpha), alpha.max())

def to_lin(c):
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)

def to_srgb(c):
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * np.clip(c, 0, 1) ** (1 / 2.4) - 0.055)

lin = to_lin(rgb)
L = 0.2126 * lin[:, :, 0] + 0.7152 * lin[:, :, 1] + 0.0722 * lin[:, :, 2]

def win_max(x, r):
    out = x.copy()
    for _ in range(r):
        out = np.maximum(out, np.roll(out, 1, 1)); out = np.maximum(out, np.roll(out, -1, 1))
        out = np.maximum(out, np.roll(out, 1, 0)); out = np.maximum(out, np.roll(out, -1, 0))
    return out

base = np.maximum(win_max(L, 24), 1e-4)
s = np.clip(L / base, 0, 1.5)

# 纯色：把 s>=0.95 的像素颜色按 3x3 反复扩散填补（近似 inpaint）
pure = lin.copy()
known = s >= 0.95
for _ in range(24):
    acc = np.zeros_like(lin); cnt = np.zeros(known.shape, np.float32)
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            acc += np.roll(np.roll(np.where(known[..., None], lin, 0), dy, 0), dx, 1)
            cnt += np.roll(np.roll(known.astype(np.float32), dy, 0), dx, 1)
    fill = (~known) & (cnt > 0)
    pure[fill] = (acc[fill] / cnt[fill][:, None])
    known = known | fill

def ramp3(x):
    return np.where(x > 0.62, 1.0, np.where(x > 0.35, 0.80, 0.60)).astype(np.float32)

out = pure * ramp3(s)[..., None]
out_srgb = to_srgb(out)

def lab(img):
    m = img.reshape(-1, 3)
    X = m @ np.array([0.4124, 0.3576, 0.1805])
    Y = m @ np.array([0.2126, 0.7152, 0.0722])
    Z = m @ np.array([0.0193, 0.1192, 0.9505])
    def f(t): return np.where(t > 0.008856, np.cbrt(t), 7.787 * t + 16 / 116)
    fx, fy, fz = f(X / 0.95047), f(Y), f(Z / 1.08883)
    return np.stack([116 * fy - 16, 500 * (fx - fy), 200 * (fy - fz)], 1)

def report(name, y0, x0, n=512):
    sl = (slice(y0, y0 + n), slice(x0, x0 + n))
    roi_lin = lin[sl]; roi_out = out[sl]; roi_s = s[sl]
    # 只统计"真正的贴图内容"：排除近白底（S<0.02 且 L>0.9）
    mx = roi_lin.max(axis=2); mn = roi_lin.min(axis=2)
    Sat = np.where(mx > 1e-5, (mx - mn) / np.maximum(mx, 1e-5), 0)
    valid = ~((Sat < 0.02) & (roi_lin.mean(axis=2) > 0.9))
    e = lab(to_srgb(roi_lin)[valid]) - lab(to_srgb(np.clip(roi_out, 0, 1))[valid])
    dE = np.sqrt((e ** 2).sum(1))
    print(f"{name:8s} 有效px {valid.sum():6d}  ΔE 中位 {np.median(dE):5.1f}  p90 {np.percentile(dE,90):5.1f}  "
          f"ΔE>10 占 {(dE>10).mean()*100:5.1f}%")
    # 拼图：原图 | 纯色 | 重建 | 明暗层
    def to8(x): return (np.clip(to_srgb(np.clip(x, 0, 1)), 0, 1) * 255).astype(np.uint8)
    flat = to8(pure[sl] * (valid[..., None] | 0) + (1 - valid[..., None]) * 0.92)
    rec = to8(roi_out * (valid[..., None] | 0) + (1 - valid[..., None]) * 0.92)
    shade = (np.clip(ramp3(roi_s), 0, 1) * 255).astype(np.uint8)
    shade = np.stack([shade] * 3, -1)
    row = np.concatenate([to8(roi_lin), flat, rec, shade], 1)
    Image.fromarray(row).save(rf"D:\Evil Luce\import\atlas_{name}.png")

report("face", 60, 120, 900)
report("hair", 1100, 60, 700)

from PIL import Image
import numpy as np, os

prefix = "MG"
tags = ["0_front", "1_side", "2_back", "3_reset"]

def load(p):
    return np.array(Image.open(p).convert("RGB")).astype(np.float32)

def LS(a):
    R, G, Bc = a[:, :, 0], a[:, :, 1], a[:, :, 2]
    L = 0.299 * R + 0.587 * G + 0.114 * Bc
    mx = np.maximum.reduce([R, G, Bc]); mn = np.minimum.reduce([R, G, Bc])
    S = np.where(mx > 0, (mx - mn) / np.maximum(mx, 1), 0)
    return L, S

def grass(a):
    R, G, Bc = a[:, :, 0], a[:, :, 1], a[:, :, 2]
    return (G > R + 12) & (G > Bc + 20)

def sky(a):
    R, G, Bc = a[:, :, 0], a[:, :, 1], a[:, :, 2]
    return (Bc > R + 18) & (Bc > 150)

def erode(m, r):
    out = m.copy()
    for _ in range(r):
        e = out.copy()
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                if dx == 0 and dy == 0: continue
                e &= np.roll(np.roll(out, dy, 0), dx, 1)
        out = e
    return out

def blockfilter(m, b=20, t=80):
    H, W = m.shape; h, w = H // b, W // b
    blk = m[:h * b, :w * b].reshape(h, b, w, b).sum(axis=(1, 3))
    big = np.repeat(np.repeat(blk >= t, b, 0), b, 1)
    out = np.zeros_like(m); out[:h * b, :w * b] = big
    d = out.copy()
    d |= np.roll(out, b, 0); d |= np.roll(out, -b, 0)
    d |= np.roll(out, b, 1); d |= np.roll(out, -b, 1)
    return m & d

# 角色掩码只用正面这一对算（变化最大、已验证覆盖角色），其余光位复用同一掩码
ao = load(rf"D:\Evil Luce\import\{prefix}_0_front_off.png")
an = load(rf"D:\Evil Luce\import\{prefix}_0_front_on.png")
d = np.abs(an - ao).max(axis=2)
m = blockfilter((d > 2.5) & ~(grass(ao) | grass(an)) & ~(sky(ao) | sky(an)))
mask = erode(m, 3)
print("mask px", int(mask.sum()))

print(f"{'光位':8s}{'暗L_off':>8s}{'暗L_on':>8s}{'ΔL':>7s}{'暗S_off':>8s}{'暗S_on':>7s}{'ΔS':>7s}{'中线ΔL':>8s}{'p90ΔL':>7s}{'p10ΔL':>7s}{'灰变%':>7s}{'整体ΔL':>7s}")
for t in tags:
    po = rf"D:\Evil Luce\import\{prefix}_{t}_off.png"; pn = rf"D:\Evil Luce\import\{prefix}_{t}_on.png"
    A, Bn = load(po), load(pn)
    Lo, So = LS(A); Ln, Sn = LS(Bn)
    lo, so, ln, sn = Lo[mask], So[mask], Ln[mask], Sn[mask]
    idx = np.argsort(lo); k = max(1, int(len(idx) * 0.30)); dk = idx[:k]
    dL = ln - lo
    gray = ((lo > 45) & (sn < 0.10) & (so > 0.15)).mean() * 100
    print(f"{t:8s}{lo[dk].mean():8.1f}{ln[dk].mean():8.1f}{ln[dk].mean()-lo[dk].mean():+7.1f}"
          f"{so[dk].mean():8.3f}{sn[dk].mean():7.3f}{sn[dk].mean()-so[dk].mean():+7.3f}"
          f"{np.median(dL):+8.1f}{np.percentile(dL,90):+7.1f}{np.percentile(dL,10):+7.1f}"
          f"{gray:6.1f}%{ln.mean()-lo.mean():+7.1f}")

from PIL import Image
import numpy as np, os, sys

prefix = sys.argv[1] if len(sys.argv) > 1 else "MQ"
tags = sys.argv[2].split(",") if len(sys.argv) > 2 else ["0_default", "1_y011", "2_y023", "3_pitchup", "4_pitchdn", "5_side", "6_reset"]
B, BT = 20, 80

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

def blockfilter(m, b=B, t=BT):
    H, W = m.shape; h, w = H // b, W // b
    blk = m[:h * b, :w * b].reshape(h, b, w, b).sum(axis=(1, 3))
    big = np.repeat(np.repeat(blk >= t, b, 0), b, 1)
    out = np.zeros_like(m); out[:h * b, :w * b] = big
    d = out.copy()
    d |= np.roll(out, b, 0); d |= np.roll(out, -b, 0)
    d |= np.roll(out, b, 1); d |= np.roll(out, -b, 1)
    return m & d

def charmask(ao, an):
    d = np.abs(an - ao).max(axis=2)
    m = (d > 2.5) & ~(grass(ao) | grass(an)) & ~(sky(ao) | sky(an))
    return blockfilter(m)

print(f"{'机位':11s}{'角色px':>8s}{'暗L_off':>8s}{'暗L_on':>8s}{'ΔL':>7s}{'暗S_off':>8s}{'暗S_on':>7s}{'ΔS':>7s}{'ΔL中位':>8s}{'ΔLp90':>7s}{'灰变%':>7s}")
for t in tags:
    po = rf"D:\Evil Luce\import\{prefix}_{t}_off.png"; pn = rf"D:\Evil Luce\import\{prefix}_{t}_on.png"
    if not (os.path.exists(po) and os.path.exists(pn)):
        continue
    ao, an = load(po), load(pn)
    m = charmask(ao, an)
    interior = erode(m, 3)
    if interior.sum() < 300:
        print(f"{t:11s}{int(m.sum()):8d}  角色太小，跳过"); continue
    Lo, So = LS(ao); Ln, Sn = LS(an)
    lo, so, ln, sn = Lo[interior], So[interior], Ln[interior], Sn[interior]
    idx = np.argsort(lo); k = max(1, int(len(idx) * 0.30)); dk = idx[:k]
    dL = ln - lo
    gray = ((lo > 45) & (sn < 0.10) & (so > 0.15)).mean() * 100
    print(f"{t:11s}{int(m.sum()):8d}{lo[dk].mean():8.1f}{ln[dk].mean():8.1f}"
          f"{ln[dk].mean()-lo[dk].mean():+7.1f}{so[dk].mean():8.3f}{sn[dk].mean():7.3f}"
          f"{sn[dk].mean()-so[dk].mean():+7.3f}{np.median(dL):+8.1f}{np.percentile(dL,90):+7.1f}{gray:6.1f}%")
    if t == "0_default":
        vis = ao.copy(); vis[m] = np.array([255, 0, 255], np.float32)
        Image.fromarray(np.clip((vis + ao) / 2, 0, 255).astype(np.uint8)).save(r"D:\Evil Luce\import\MQ_maskvis.png")
print()
print("暗部=角色像素(去描边3px)按 off 亮度最暗30%; 灰变%= off 有彩(S>0.15)->on S<0.10 且 L>45 占比")

from PIL import Image
import numpy as np

box = (930, 335, 1110, 665)

def load(p):
    return np.array(Image.open(p).convert("RGB")).astype(np.float32)[box[1]:box[3], box[0]:box[2]]

def parts(a):
    R, G, B = a[:, :, 0], a[:, :, 1], a[:, :, 2]
    grass = (G > R + 12) & (G > B + 20)
    sky = (B > R + 18) & (B > 150)
    L = 0.299 * R + 0.587 * G + 0.114 * B
    mx = np.maximum.reduce([R, G, B]); mn = np.minimum.reduce([R, G, B])
    S = np.where(mx > 0, (mx - mn) / np.maximum(mx, 1), 0)
    return ~(grass | sky), L, S

print(f"{'光位':6s}{'暗L':>7s}{'Δ暗L':>7s}{'暗S':>7s}{'Δ暗S':>7s}{'去饱和%':>9s}{'S掉>0.08':>9s}{'ΔE暗':>7s}")
for t, lab in [("0_front", "正面"), ("1_side", "侧光"), ("2_back", "逆光")]:
    ao = load(rf"D:\Evil Luce\import\MG_{t}_off.png")
    an = load(rf"D:\Evil Luce\import\MG_{t}_on.png")
    bo, Lo, So = parts(ao)
    bn, Ln, Sn = parts(an)
    m = bo & bn                      # 两帧都判为角色，排除描边宽度变化带来的边缘像素
    lo, so, ln, sn = Lo[m], So[m], Ln[m], Sn[m]
    idx = np.argsort(lo); k = max(1, int(len(idx) * 0.30)); dk = idx[:k]
    desat = ((so > 0.15) & (sn < 0.10)).mean() * 100
    drop = ((so - sn) > 0.08).mean() * 100
    dE = (np.abs(ln - lo)[dk]).mean()
    print(f"{lab:6s}{lo[dk].mean():7.1f}{ln[dk].mean()-lo[dk].mean():+7.1f}"
          f"{so[dk].mean():7.3f}{sn[dk].mean()-so[dk].mean():+7.3f}{desat:8.1f}%{drop:8.1f}%{dE:7.1f}")
print()
print("去饱和% = 原本有彩(S>0.15)且变中性(S<0.10)的角色像素占比；S掉>0.08 = 饱和度下降超过 0.08 的占比")

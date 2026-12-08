from PIL import Image
import numpy as np

box = (930, 335, 1110, 665)

def stats(p):
    a = np.array(Image.open(p).convert("RGB")).astype(np.float32)[box[1]:box[3], box[0]:box[2]]
    R, G, B = a[:, :, 0], a[:, :, 1], a[:, :, 2]
    grass = (G > R + 12) & (G > B + 20)
    sky = (B > R + 18) & (B > 150)
    body = ~(grass | sky)
    L = 0.299 * R + 0.587 * G + 0.114 * B
    mx = np.maximum.reduce([R, G, B]); mn = np.minimum.reduce([R, G, B])
    S = np.where(mx > 0, (mx - mn) / np.maximum(mx, 1), 0)
    Lb, Sb = L[body], S[body]
    idx = np.argsort(Lb); k = max(1, int(len(idx) * 0.30)); dk = idx[:k]
    gray = ((Lb > 45) & (Sb < 0.10)).mean() * 100
    return Lb.mean(), Lb[dk].mean(), Sb[dk].mean(), Sb.mean(), gray, int(body.sum())

print(f"{'光位':8s}{'档':4s}{'整体L':>7s}{'暗L':>7s}{'暗S':>7s}{'bodyS':>7s}{'灰占比%':>8s}{'px':>7s}")
for t, lab in [("0_front", "正面"), ("1_side", "侧光"), ("2_back", "逆光"), ("3_reset", "复原")]:
    for m, ml in [("off", "cel"), ("on", "NPR")]:
        L, Ld, Sd, S, g, n = stats(rf"D:\Evil Luce\import\MG_{t}_{m}.png")
        print(f"{lab:8s}{ml:4s}{L:7.1f}{Ld:7.1f}{Sd:7.3f}{S:7.3f}{g:7.2f}%{n:7d}")
    a = stats(rf"D:\Evil Luce\import\MG_{t}_off.png"); b = stats(rf"D:\Evil Luce\import\MG_{t}_on.png")
    print(f"{'':8s}{'Δ':4s}{b[0]-a[0]:+7.1f}{b[1]-a[1]:+7.1f}{b[2]-a[2]:+7.3f}{b[3]-a[3]:+7.3f}{b[4]-a[4]:+7.2f}%")

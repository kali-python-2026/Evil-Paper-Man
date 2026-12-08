from PIL import Image
import numpy as np, sys

box = (880, 300, 1160, 700)

def load(p):
    a = np.array(Image.open(p).convert("RGB")).astype(np.float32)
    return a

def stats(a):
    sub = a[box[1]:box[3], box[0]:box[2]]
    R, G, B = sub[:, :, 0], sub[:, :, 1], sub[:, :, 2]
    grass = (G > R + 12) & (G > B + 20)
    sky = (B > R + 18) & (B > 150)
    body = ~(grass | sky)
    L = 0.299 * R + 0.587 * G + 0.114 * B
    mx = np.maximum.reduce([R, G, B]); mn = np.minimum.reduce([R, G, B])
    S = np.where(mx > 0, (mx - mn) / np.maximum(mx, 1), 0)
    Lb, Sb = L[body], S[body]
    idx = np.argsort(Lb)
    n = len(idx)
    dark = idx[:max(1, int(n * 0.30))]
    # 整片发灰的两个判据：暗部均值 S 崩、以及亮暗过渡区（L 60~120 且 S<0.10）占比
    grayband = ((Lb > 55) & (Lb < 130) & (Sb < 0.10)).mean()
    return dict(n=n, L=Lb.mean(), Ldark=Lb[dark].mean(), Sdark=Sb[dark].mean(),
                Sbody=Sb.mean(), Lhi=Lb[int(n*0.85):].mean(), gray=grayband)

tags = ["0_y000", "1_y028", "2_y074", "3_y108_up", "4_down", "5_y000_back"]
print(f"{'帧':12s}{'档':5s}{'body':>7s}{'暗部L':>7s}{'暗部S':>7s}{'bodyS':>7s}{'整体L':>7s}{'高光L':>7s}{'灰带':>7s}")
rows = {}
for t in tags:
    d = {}
    for pre, mode in [("SD", "off"), ("SW", "NPR")]:
        try:
            st = stats(load(rf"D:\Evil Luce\import\{pre}_{t}.jpg"))
        except FileNotFoundError:
            print(t, pre, "missing"); continue
        d[mode] = st
        print(f"{t:12s}{mode:5s}{st['n']:7d}{st['Ldark']:7.1f}{st['Sdark']:7.3f}{st['Sbody']:7.3f}{st['L']:7.1f}{st['Lhi']:7.1f}{st['gray']*100:6.2f}%")
    if len(d) == 2:
        rows[t] = d
        print(f"{'':12s}{'Δ':5s}{'':7s}{d['NPR']['Ldark']-d['off']['Ldark']:+7.1f}"
              f"{d['NPR']['Sdark']-d['off']['Sdark']:+7.3f}{d['NPR']['Sbody']-d['off']['Sbody']:+7.3f}"
              f"{d['NPR']['L']-d['off']['L']:+7.1f}{d['NPR']['Lhi']-d['off']['Lhi']:+7.1f}"
              f"{(d['NPR']['gray']-d['off']['gray'])*100:+6.2f}%")
print()
if rows:
    dL = [r['NPR']['Ldark'] - r['off']['Ldark'] for r in rows.values()]
    dS = [r['NPR']['Sdark'] - r['off']['Sdark'] for r in rows.values()]
    dg = [r['NPR']['gray'] - r['off']['gray'] for r in rows.values()]
    print(f"暗部ΔL 范围 {min(dL):+.1f} ~ {max(dL):+.1f}   暗部ΔS 范围 {min(dS):+.3f} ~ {max(dS):+.3f}")
    print(f"灰带占比 Δ  范围 {min(dg)*100:+.2f}% ~ {max(dg)*100:+.2f}%")

from PIL import Image
import numpy as np
def A(p): return np.array(Image.open(p).convert("RGB")).astype(np.float32)
on=A(r"D:\Evil Luce\import\vf_tint_final.jpg"); off=A(r"D:\Evil Luce\import\vf_off_final.jpg"); t0=A(r"D:\Evil Luce\import\vf_t0.jpg")
print("近处地面: off %.1f / on %.1f" % (off[640:800,560:940].mean(), on[640:800,560:940].mean()))
print("探针框 (1150..1600,250..700): %.1f（应为天空/草，无粉块）" % on[250:700,1150:1600].mean())
for y0,y1 in [(420,470),(470,520)]:
    for n,a in [("off",off),("tint0(纯环境)",t0),("tint1(定稿)",on)]:
        r=a[y0:y1,300:1500].reshape(-1,3); m=r.mean(0)
        print(f"  y{y0}-{y1} {n:14s} {m[0]:6.1f}/{m[1]:6.1f}/{m[2]:6.1f}  R/G {m[0]/m[1]:.3f} B/G {m[2]/m[1]:.3f}")
    print()

from PIL import Image
import numpy as np
def A(p): return np.array(Image.open(p).convert("RGB")).astype(np.float32)
o=A(r"D:\Evil Luce\import\vf_final_off.jpg")
T={k:A(rf"D:\Evil Luce\import\vf_t{k}.jpg") for k in ["0","0.55","1.0"]}
print("近处地面 off %.1f  " % o[640:800,560:940].mean() + "  ".join(f"t{k} {v[640:800,560:940].mean():.1f}" for k,v in T.items()))
for y0,y1 in [(420,470),(470,520)]:
    for n,a in [("off",o)]+[(f"tint{k}",v) for k,v in T.items()]:
        r=a[y0:y1,300:1500].reshape(-1,3); m=r.mean(0)
        print(f"  y{y0}-{y1} {n:9s} {m[0]:6.1f}/{m[1]:6.1f}/{m[2]:6.1f}   R/G {m[0]/m[1]:.3f}  B/G {m[2]/m[1]:.3f}")
    print()

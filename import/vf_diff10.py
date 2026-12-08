from PIL import Image
import numpy as np
def A(p): return np.array(Image.open(p).convert("RGB")).astype(np.float32)
o=A(r"D:\Evil Luce\import\vf_off5.jpg"); d=A(r"D:\Evil Luce\import\vf_def.jpg")
S={k:A(rf"D:\Evil Luce\import\vf_s{k}.jpg") for k in ["2.8","3.4","4.2"]}
for y0,y1 in [(420,470),(470,520),(520,580)]:
    for n,a in [("off",o),("旧",d)]+[(f"sun{k}",v) for k,v in S.items()]:
        r=a[y0:y1,300:1500].reshape(-1,3); m=r.mean(0)
        print(f"  y{y0}-{y1} {n:7s} {m[0]:6.1f}/{m[1]:6.1f}/{m[2]:6.1f}  L {r.mean():6.1f}")
    print()
print("近处地面: " + "  ".join(f"{n} {a[640:800,560:940].mean():.1f}" for n,a in [("off",o)]+[(f"s{k}",v) for k,v in S.items()]))

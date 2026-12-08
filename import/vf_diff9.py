from PIL import Image
import numpy as np
def A(p): return np.array(Image.open(p).convert("RGB")).astype(np.float32)
o=A(r"D:\Evil Luce\import\vf_off5.jpg"); d=A(r"D:\Evil Luce\import\vf_def.jpg"); e=A(r"D:\Evil Luce\import\vf_env2.jpg")
print("近处地面 off %.1f / env2 %.1f" % (o[640:800,560:940].mean(), e[640:800,560:940].mean()))
for y0,y1 in [(420,470),(470,520),(520,580)]:
    for n,a in [("off",o),("旧",d),("环境v2",e)]:
        r=a[y0:y1,300:1500].reshape(-1,3); m=r.mean(0)
        print(f"  y{y0}-{y1} {n:7s} {m[0]:6.1f}/{m[1]:6.1f}/{m[2]:6.1f}  L {r.mean():6.1f}")
    print()

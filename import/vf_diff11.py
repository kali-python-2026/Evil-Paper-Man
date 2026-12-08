from PIL import Image
import numpy as np
def A(p): return np.array(Image.open(p).convert("RGB")).astype(np.float32)
o=A(r"D:\Evil Luce\import\vf_off5.jpg"); b=A(r"D:\Evil Luce\import\vf_s3.4.jpg"); g=A(r"D:\Evil Luce\import\vf_green.jpg")
for y0,y1 in [(420,470),(470,520)]:
    for n,a in [("off",o),("蓝(天空主导)",b),("绿(草地主导)",g)]:
        r=a[y0:y1,300:1500].reshape(-1,3); m=r.mean(0)
        print(f"  y{y0}-{y1} {n:12s} {m[0]:6.1f}/{m[1]:6.1f}/{m[2]:6.1f}")
    print()

from PIL import Image
import numpy as np
def A(p): return np.array(Image.open(p).convert("RGB")).astype(np.float32)
o=A(r"D:\Evil Luce\import\vf_off5.jpg"); r=A(r"D:\Evil Luce\import\vf_red.jpg")
for y0,y1 in [(420,470),(470,520)]:
    x=o[y0:y1,300:1500].reshape(-1,3).mean(0); z=r[y0:y1,300:1500].reshape(-1,3).mean(0)
    print(f"y{y0}-{y1} off {x[0]:.0f}/{x[1]:.0f}/{x[2]:.0f}  amb=红 {z[0]:.0f}/{z[1]:.0f}/{z[2]:.0f}")

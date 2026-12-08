from PIL import Image
import numpy as np
def L(p): return np.array(Image.open(p).convert("RGB")).astype(np.float32)
o=L(r"D:\Evil Luce\import\vf_off3.jpg"); a=L(r"D:\Evil Luce\import\vf_035.jpg"); b=L(r"D:\Evil Luce\import\vf_08.jpg")
box=(560,640,940,800)
print("近处地面:  off %.1f  0.035 %.1f  0.08 %.1f" % (o[640:800,560:940].mean(), a[640:800,560:940].mean(), b[640:800,560:940].mean()))
for y0,y1 in [(380,420),(420,470),(470,520),(520,580)]:
    print(f"  y{y0}-{y1}: off {o[y0:y1].mean():5.1f} | 0.035 {a[y0:y1].mean():5.1f} (+{a[y0:y1].mean()-o[y0:y1].mean():4.1f}) | 0.08 {b[y0:y1].mean():5.1f} (+{b[y0:y1].mean()-o[y0:y1].mean():4.1f})")

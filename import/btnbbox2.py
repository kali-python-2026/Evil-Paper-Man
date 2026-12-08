import numpy as np
from PIL import Image
for p in [r"D:\Evil Luce\import\menu_fix2.jpg", r"D:\Evil Luce\import\menu_fix_full.jpg"]:
    im = np.array(Image.open(p).convert("RGB")).astype(np.int16)
    sub = im[60:320, 80:520]
    R,G,B = sub[:,:,0], sub[:,:,1], sub[:,:,2]
    m = (B>225)&(B-R>=8)&(B-G>=5)&(R>215)
    ys,xs = np.where(m)
    print(p.split('\\')[-1], "x", xs.min()+80, xs.max()+80, "y", ys.min()+60, ys.max()+60,
          "w", xs.max()-xs.min()+1, "h", ys.max()-ys.min()+1, "n", len(xs))

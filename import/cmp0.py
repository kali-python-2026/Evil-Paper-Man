from PIL import Image, ImageChops
import numpy as np
for tag in ["3_reset","1_side","0_front","2_back"]:
    a=np.asarray(Image.open(r"D:\Evil Luce\import\ref\PD0_%s.png"%tag).convert("RGB")).astype(int)
    b=np.asarray(Image.open(r"D:\Evil Luce\import\NEW0_%s.png"%tag).convert("RGB")).astype(int)
    print(tag, a.shape, b.shape)
    if a.shape==b.shape:
        d=np.abs(a-b)
        print("   maxdiff",d.max()," 差异像素",int((d.max(axis=2)>0).sum())," >8 的像素",int((d.max(axis=2)>8).sum()))
        ys,xs=np.where(d.max(axis=2)>8)
        if len(xs): print("   bbox",xs.min(),ys.min(),xs.max(),ys.max())

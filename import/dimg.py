from PIL import Image
import numpy as np
A=np.asarray(Image.open(r"D:\Evil Luce\import\A0.png").convert("RGB")).astype(int)
for n in ["Am16.png","Apm16.png","LAYfull_0_front.png"]:
    B=np.asarray(Image.open(r"D:\Evil Luce\import\\"+n).convert("RGB")).astype(int)
    d=np.abs(A-B).max(axis=2)
    print(n, "diff>8:",int((d>8).sum()), "diff>0:",int((d>0).sum()))
    ys,xs=np.where(d>8)
    if len(xs): print("   bbox", xs.min(),ys.min(),xs.max(),ys.max())

from PIL import Image
import numpy as np
A=np.asarray(Image.open(r"D:\Evil Luce\import\LAYbody_0_front.png").convert("RGB")).astype(int)
B=np.asarray(Image.open(r"D:\Evil Luce\import\LAYfull_0_front.png").convert("RGB")).astype(int)
d=np.abs(A-B).max(axis=2)
print("diff>8:",int((d>8).sum()))
ys,xs=np.where(d>8)
print("bbox",xs.min(),ys.min(),xs.max(),ys.max())
# 可视化：变化处涂红
vis=A.copy(); vis[d>8]=[255,0,0]
Image.fromarray(vis.astype(np.uint8)).crop((700,330,930,700)).resize((230*4,370*4),Image.NEAREST).save(r"D:\Evil Luce\import\z_layerdiff.png")
print("ok")

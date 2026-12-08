import numpy as np
from PIL import Image
for p in [r"D:\Evil Luce\import\menu_fix2.jpg", r"D:\Evil Luce\import\menu_fix_full.jpg"]:
    im = np.array(Image.open(p).convert("RGB")).astype(np.int16)
    crop = im[0:420, 0:620]
    m = (crop[:,:,0]>200)&(crop[:,:,1]>200)&(crop[:,:,2]>200)
    ys,xs = np.where(m)
    if len(xs)==0:
        print(p,"none"); continue
    print(p.split('\\')[-1], "bbox x",xs.min(),xs.max(),"y",ys.min(),ys.max(),"w",xs.max()-xs.min()+1,"h",ys.max()-ys.min()+1,"px",len(xs))

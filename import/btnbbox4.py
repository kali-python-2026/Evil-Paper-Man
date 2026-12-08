import numpy as np
from PIL import Image
for p in [r"D:\Evil Luce\import\menu_fix2.jpg", r"D:\Evil Luce\import\menu_fix_full.jpg"]:
    im = np.array(Image.open(p).convert("RGB")).astype(np.int16)
    m = (np.abs(im[:,:,0]-238)<=14)&(np.abs(im[:,:,1]-244)<=14)&(np.abs(im[:,:,2]-255)<=14)
    m[:, :120] = False; m[:, 480:] = False; m[:90, :] = False; m[340:, :] = False
    ys,xs = np.where(m)
    print(p.split('\\')[-1], "x",xs.min(),xs.max(),"y",ys.min(),ys.max(),
          "w",xs.max()-xs.min()+1,"h",ys.max()-ys.min()+1,"n",len(xs))

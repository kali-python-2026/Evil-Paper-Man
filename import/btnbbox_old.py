import numpy as np
from PIL import Image
im = np.array(Image.open(r"D:\Evil Luce\import\old_btn.png").convert("RGB")).astype(np.int16)
print("size", im.shape)
m = (np.abs(im[:,:,0]-238)<=15)&(np.abs(im[:,:,1]-244)<=15)&(np.abs(im[:,:,2]-255)<=15)
m[:, :150]=False; m[:, 520:]=False; m[:120,:]=False; m[360:,:]=False
ys,xs=np.where(m)
print("old user shot bbox x",xs.min(),xs.max(),"y",ys.min(),ys.max(),
      "w",xs.max()-xs.min()+1,"h",ys.max()-ys.min()+1,"n",len(xs))

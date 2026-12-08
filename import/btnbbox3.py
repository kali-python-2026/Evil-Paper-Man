import numpy as np
from PIL import Image
try:
    from scipy import ndimage as ndi
    ok=True
except Exception:
    ok=False
print("scipy", ok)
for p in [r"D:\Evil Luce\import\menu_fix2.jpg", r"D:\Evil Luce\import\menu_fix_full.jpg"]:
    im = np.array(Image.open(p).convert("RGB")).astype(np.int16)
    m = (np.abs(im[:,:,0]-238)<=12)&(np.abs(im[:,:,1]-244)<=12)&(np.abs(im[:,:,2]-255)<=12)
    if ok:
        lab,n = ndi.label(m)
        sizes = ndi.sum(m, lab, range(1,n+1))
        big = int(np.argmax(sizes))+1
        ys,xs = np.where(lab==big)
        print(p.split('\\')[-1], "blobs",n,"x",xs.min(),xs.max(),"y",ys.min(),ys.max(),
              "w",xs.max()-xs.min()+1,"h",ys.max()-ys.min()+1,"n",len(xs))

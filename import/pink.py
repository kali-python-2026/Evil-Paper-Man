from PIL import Image
import numpy as np
def pink(path):
    a=np.asarray(Image.open(path).convert("RGB")).astype(int)
    sub=a[330:700,700:930]
    r,g,b=sub[:,:,0],sub[:,:,1],sub[:,:,2]
    m=(np.abs(r-190)<28)&(np.abs(g-160)<30)&(np.abs(b-155)<30)&(r-g>12)&(r-g<45)&(np.abs(g-b)<14)
    return int(m.sum())
for n in ["LAYbody_0_front.png","LAYfull_0_front.png","A0.png","Am16.png","Apm16.png"]:
    print(n, pink(r"D:\Evil Luce\import\\"+n))

from PIL import Image
import numpy as np
im=Image.open(r"D:\Evil Luce\import\T_armbody.png").convert("RGB")
print(im.size)
im.resize((im.width//2,im.height//2),Image.LANCZOS).save(r"D:\Evil Luce\import\z_armbody_half.png")
a=np.asarray(im).astype(int)
# find the character: search for saturated red/blue clusters in center
sub=a[300:800, 600:1000]
# report distinct strong colors
red=(sub[:,:,0]>120)&(sub[:,:,1]<80)&(sub[:,:,2]<80)
blue=(sub[:,:,2]>150)&(sub[:,:,0]<120)
print("red px",red.sum(),"blue px",blue.sum())
ys,xs=np.where(red); print("red bbox in sub", xs.min()+600,ys.min()+300,xs.max()+600,ys.max()+300)
ys,xs=np.where(blue); print("blue bbox in sub", xs.min()+600,ys.min()+300,xs.max()+600,ys.max()+300)

import numpy as np
from PIL import Image
base=np.asarray(Image.open(r"D:\Evil Luce\x64\Release\textures\sdf_char_final.png").convert("RGBA")).astype(np.int16)
new =np.asarray(Image.open(r"D:\Evil Luce\x64\Release\textures\sdf_char_final_hand.png").convert("RGBA")).astype(np.int16)
H=base.shape[0]; CH=H//2
b=base[CH:,:,:]; n=new[CH:,:,:]
R,G,B,A=b[...,0],b[...,1],b[...,2],b[...,3]
red=(A>128)&(R>100)&(R-B>55)&(G<100)
warm=(n[...,3]>16)&(n[...,0]>195)&(n[...,2]>145)&((n[...,0]-n[...,2])>=12)&(n[...,1]>180)
viol=red&warm
print("绶带/红袍被肤色盖掉:",int(viol.sum()),"格px")
if viol.sum():
    ys,xs=np.where(viol); print("bbox x[%d,%d] y[%d,%d]"%(xs.min(),xs.max(),ys.min(),ys.max()))
dark=(A>128)&(n[...,3]>16)
lum=0.2126*n[...,0]+0.7152*n[...,1]+0.0722*n[...,2]
print("新增墨线/暗块:",int((dark&(lum<55)&~(0.2126*R+0.7152*G+0.0722*B<55)).sum()))

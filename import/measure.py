import numpy as np
from PIL import Image
im=np.asarray(Image.open("D:/Evil Luce/import/fv0_0.jpg").convert("RGB")).astype(np.int16)
# 角色：红缎带/蓝发，排除绿草与蓝天
r,g,b=im[:,:,0],im[:,:,1],im[:,:,2]
m=((r>110)&(g<95)&(b<95))|((b>150)&(r<160)&(g>140))   # 红 + 青蓝发
ys,xs=np.nonzero(m)
ys2,xs2=ys[(ys>200)&(ys<1050)],xs[(ys>200)&(ys<1050)]
print("bbox y",ys2.min(),ys2.max(),"h=",ys2.max()-ys2.min())
print("bbox x",xs2.min(),xs2.max(),"w=",xs2.max()-xs2.min())
print("纹理 320x480 -> 屏幕缩放 x",round((xs2.max()-xs2.min())/320,2),"y",round((ys2.max()-ys2.min())/480,2))

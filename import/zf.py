from PIL import Image
import numpy as np
box=(700,350,900,690)
# 1) 0 vs old 0 是否一致（相机同机位前提下）
a=np.asarray(Image.open(r"D:\Evil Luce\import\F0.png").convert("RGB")).astype(int)[350:690,700:900]
b=np.asarray(Image.open(r"D:\Evil Luce\import\ref\PD0_1_side.png").convert("RGB")).astype(int)[350:690,700:900]
print("F0 vs old0  最大通道差",np.abs(a-b).max(),"差异像素",int((np.abs(a-b).max(axis=2)>8).sum()))
# 2) 拼图
items=["F0.png","F16.png","Rm16.png"]
ims=[Image.open(r"D:\Evil Luce\import\\"+f).convert("RGB").crop(box) for f in items]
ims=[i.resize((i.width*4,i.height*4),Image.NEAREST) for i in ims]
p=Image.new("RGB",(sum(i.width for i in ims)+32,ims[0].height),(255,0,255))
x=0
for i in ims: p.paste(i,(x,0)); x+=i.width+16
p.save(r"D:\Evil Luce\import\z_step12_final.png"); print("final",p.size)

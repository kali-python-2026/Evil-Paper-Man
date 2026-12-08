from PIL import Image
import numpy as np
box=(700,350,900,690)
a=np.asarray(Image.open(r"D:\Evil Luce\import\D_def.png").convert("RGB")).astype(int)
b=np.asarray(Image.open(r"D:\Evil Luce\import\D_fallback.png").convert("RGB")).astype(int)
sa,sb=a[350:690,700:900],b[350:690,700:900]
d=np.abs(sa-sb).max(axis=2)
print("default vs fallback  最大通道差",d.max(),"差异>8 像素",int((d>8).sum()),"/",d.size)
ims=[Image.open(r"D:\Evil Luce\import\\"+f).convert("RGB").crop(box) for f in ["D_def.png","D_fallback.png"]]
ims=[i.resize((i.width*4,i.height*4),Image.NEAREST) for i in ims]
p=Image.new("RGB",(ims[0].width*2+16,ims[0].height),(255,0,255))
p.paste(ims[0],(0,0)); p.paste(ims[1],(ims[0].width+16,0))
p.save(r"D:\Evil Luce\import\z_defD.png"); print("ok",p.size)

from PIL import Image
import numpy as np
a=Image.open("D:/Evil Luce/import/sf_fn80.jpg"); b=Image.open("D:/Evil Luce/import/dw_n80.jpg")
box=(1060,520,1400,900)
z1=a.crop(box).resize(((box[2]-box[0])*2,(box[3]-box[1])*2),Image.NEAREST)
z2=b.crop(box).resize(((box[2]-box[0])*2,(box[3]-box[1])*2),Image.NEAREST)
s=Image.new("RGB",(z1.width*2,z1.height),(0,0,0)); s.paste(z2,(0,0)); s.paste(z1,(z1.width,0))
s.save("D:/Evil Luce/import/sf_leg_zoom.jpg",quality=95)
aa=np.asarray(a).astype(int)
print("final 白块样本", [tuple(int(v) for v in aa[y,x]) for y,x in [(700,1200),(760,1210),(660,1180)]])
bb=np.asarray(b).astype(int)
print("layered 同点", [tuple(int(v) for v in bb[y,x]) for y,x in [(700,1200),(760,1210),(660,1180)]])

from PIL import Image
import numpy as np
box=(760,340,1260,940)
a=np.asarray(Image.open("D:/Evil Luce/import/sf_b80.jpg").convert("RGB").crop(box)).astype(np.int16)
b=np.asarray(Image.open("D:/Evil Luce/import/sf_fn80.jpg").convert("RGB").crop(box)).astype(np.int16)
d=np.abs(a-b).mean(-1)
print("90deg mean",round(float(d.mean()),2),"gt25",round(float((d>25).mean())*100,2),"gt60",round(float((d>60).mean())*100,2))
h=np.zeros(a.shape,np.uint8); h[:,:,0]=np.clip(d*5,0,255)
s=Image.new("RGB",(a.shape[1]*3,a.shape[0]),(0,0,0))
s.paste(Image.fromarray(a.astype(np.uint8)),(0,0)); s.paste(Image.fromarray(b.astype(np.uint8)),(a.shape[1],0))
s.paste(Image.fromarray(h),(a.shape[1]*2,0))
s.save("D:/Evil Luce/import/sf_90cmp.jpg",quality=93)

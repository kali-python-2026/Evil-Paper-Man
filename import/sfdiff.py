from PIL import Image
import numpy as np
box=(760,340,1260,940)
def load(p): return np.asarray(Image.open("D:/Evil Luce/import/"+p).convert("RGB").crop(box)).astype(np.int16)
a=load("sf_base0.jpg"); b=load("sf_f0.jpg")
d=np.abs(a-b).mean(-1)
heat=np.zeros(a.shape,np.uint8)
heat[:,:,0]=np.clip(d*6,0,255)
sheet=Image.new("RGB",((box[2]-box[0])*3,box[3]-box[1]),(0,0,0))
sheet.paste(Image.fromarray(a.astype(np.uint8)),(0,0))
sheet.paste(Image.fromarray(b.astype(np.uint8)),((box[2]-box[0]),0))
sheet.paste(Image.fromarray(heat),((box[2]-box[0])*2,0))
sheet.save("D:/Evil Luce/import/sf_diff0.jpg",quality=92)
print("bbox mean", round(float(d.mean()),2), "gt25", round(float((d>25).mean())*100,2), "gt60", round(float((d>60).mean())*100,2))

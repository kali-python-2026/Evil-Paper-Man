from PIL import Image
import numpy as np
a=np.asarray(Image.open(r"D:\Evil Luce\import\T_armbody.png").convert("RGB")).astype(int)
b=np.asarray(Image.open(r"D:\Evil Luce\import\z_lod0.png").convert("RGB")).astype(int)
print("shapes",a.shape,b.shape)
if a.shape==b.shape:
    d=np.abs(a-b).sum(2)
    ys,xs=np.where(d>12)
    print("diff px",len(xs), "bbox", (xs.min(),ys.min(),xs.max(),ys.max()) if len(xs) else None)
# torso window
box=(735,375,835,470)
crop_a=Image.open(r"D:\Evil Luce\import\T_armbody.png").convert("RGB").crop(box)
crop_b=Image.open(r"D:\Evil Luce\import\z_lod0.png").convert("RGB").crop(box)
W,H=crop_a.size
out=Image.new("RGB",(W*2*5+10,H*5),(255,0,255))
out.paste(crop_a.resize((W*5,H*5),Image.NEAREST),(0,0))
out.paste(crop_b.resize((W*5,H*5),Image.NEAREST),(W*5+10,0))
out.save(r"D:\Evil Luce\import\z_armbody_pair.png")
# print a scanline
y=420
print("row y=%d  T_armbody x=760..800:"%y, [tuple(a[y,x]) for x in range(760,801,8)])
print("row y=%d  z_lod0   x=760..800:"%y, [tuple(b[y,x]) for x in range(760,801,8)])

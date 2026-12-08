from PIL import Image
import numpy as np
a=np.asarray(Image.open(r"D:\Evil Luce\import\G_a.png").convert("RGB")).astype(int)
b=np.asarray(Image.open(r"D:\Evil Luce\import\G_b.png").convert("RGB")).astype(int)
print("sizes",a.shape,b.shape)
if a.shape!=b.shape:
    h=min(a.shape[0],b.shape[0]); w=min(a.shape[1],b.shape[1]); a=a[:h,:w]; b=b[:h,:w]
d=np.abs(a-b).max(2)
print("maxdiff",d.max(),"px>0:",int((d>0).sum()),"px>4:",int((d>4).sum()),"px>16:",int((d>16).sum()))
# character region only
reg=d[320:660,690:900]
print("char region px>0:",int((reg>0).sum()),"max",reg.max())
box=(690,320,900,660)
ca=Image.open(r"D:\Evil Luce\import\G_a.png").convert("RGB").crop(box)
cb=Image.open(r"D:\Evil Luce\import\G_b.png").convert("RGB").crop(box)
W,H=ca.size
out=Image.new("RGB",(W*3*3+20,H*3),(255,0,255))
out.paste(ca.resize((W*3,H*3),Image.NEAREST),(0,0))
out.paste(cb.resize((W*3,H*3),Image.NEAREST),(W*3+10,0))
dd=Image.fromarray(np.clip(d[320:660,690:900]*8,0,255).astype("uint8")).convert("RGB")
out.paste(dd.resize((W*3,H*3),Image.NEAREST),(W*6+20,0))
out.save(r"D:\Evil Luce\import\z_lod_ab.png"); print("saved z_lod_ab.png")

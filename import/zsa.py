from PIL import Image
import numpy as np
T=r"D:\Evil Luce\x64\Release\textures"
new=Image.open(rf"{T}\paperdoll_atlas.png").convert("RGBA")
old=Image.open(r"D:\Evil Luce\import\bak_atlas_320.png").convert("RGBA")
def checker(w,h,s=8):
    a=np.zeros((h,w,3),np.uint8)
    for y in range(0,h,s):
        for x in range(0,w,s):
            a[y:y+s,x:x+s]= 200 if ((x//s+y//s)%2==0) else 150
    return Image.fromarray(a,"RGB")
box=(60,100,200,280)   # 手臂/绶带区
Z=6
rows=[]
for im,tag in ((old,"old"),(new,"new")):
    c=im.crop(box).resize(((box[2]-box[0])*Z,(box[3]-box[1])*Z),Image.NEAREST)
    bg=checker(c.width,c.height)
    bg.paste(c,(0,0),c)
    rows.append(bg)
out=Image.new("RGB",(rows[0].width*2+12,rows[0].height),(255,0,255))
out.paste(rows[0],(0,0)); out.paste(rows[1],(rows[0].width+12,0))
out.save(r"D:\Evil Luce\import\z_soft_arm.png")
# alpha 直方图
a=np.asarray(new)[:,:,3]
import collections
h,_=np.histogram(a,bins=[0,1,32,64,96,128,160,192,224,250,256])
print("alpha 直方图 [0,1,32,...,250,256]:",h.tolist())

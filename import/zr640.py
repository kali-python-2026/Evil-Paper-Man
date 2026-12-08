from PIL import Image
import numpy as np
box=(760,430,860,560); Z=8
outs=[]
for f in ["S0.png","R640.png"]:
    im=Image.open(r"D:\Evil Luce\import\\"+f).convert("RGB")
    c=im.crop(box); outs.append(c.resize((c.width*Z,c.height*Z),Image.NEAREST))
p=Image.new("RGB",(outs[0].width*2+12,outs[0].height),(255,0,255))
p.paste(outs[0],(0,0)); p.paste(outs[1],(outs[0].width+12,0))
p.save(r"D:\Evil Luce\import\z_res640.png"); print(p.size)
for f in ["S0.png","R640.png"]:
    a=np.asarray(Image.open(r"D:\Evil Luce\import\\"+f).convert("RGB")).astype(int)
    sub=a[300:700,660:920]
    # 非草地/天空的像素=角色近似（用蓝发/红袍等饱和度高的）
    r,g,b=sub[:,:,0],sub[:,:,1],sub[:,:,2]
    m=(r-b>40)|(b-r>60)
    ys,xs=np.where(m)
    print(f,"角色像素 bbox x[%d,%d] y[%d,%d] n=%d"%(xs.min()+660,xs.max()+660,ys.min()+300,ys.max()+300,len(xs)))

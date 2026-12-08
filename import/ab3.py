from PIL import Image
import numpy as np
pairs=[("sf_f0.jpg","sf_base0.jpg","0deg"),("sf_f45.jpg","v3_az45.jpg","45deg"),("sf_fn80.jpg","dw_n80.jpg","-80deg")]
def arr(p): return np.asarray(Image.open("D:/Evil Luce/import/"+p).convert("RGB")).astype(np.int16)
rows=[]
for fp,bp,tag in pairs:
    a=arr(fp); b=arr(bp)
    d=np.abs(a-b).mean(-1)
    # 角色掩码：两版任一与草地/天空不同的区域 -> 用「与背景色差大」近似，直接取中心区
    box=(700,300,1330,960)
    d2=d[box[1]:box[3],box[0]:box[2]]
    print(tag,"中心区 mean",round(float(d2.mean()),2),"gt25",round(float((d2>25).mean())*100,2),"% gt60",round(float((d2>60).mean())*100,2),"%")
    heat=np.zeros((d.shape[0],d.shape[1],3),np.uint8)
    heat[:,:,0]=np.clip(d*5,0,255)
    rows.append((Image.fromarray(a[box[1]:box[3],box[0]:box[2]].astype(np.uint8)),
                 Image.fromarray(b[box[1]:box[3],box[0]:box[2]].astype(np.uint8)),
                 Image.fromarray(heat[box[1]:box[3],box[0]:box[2]])))
W,H=rows[0][0].size
s=Image.new("RGB",(W*3,H*3),(0,0,0))
for i,(x,y,z) in enumerate(rows):
    s.paste(y,(0,i*H)); s.paste(x,(W,i*H)); s.paste(z,(W*2,i*H))
s.save("D:/Evil Luce/import/sf_ab3.jpg",quality=93)

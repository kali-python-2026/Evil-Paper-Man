from PIL import Image, ImageDraw
import numpy as np
ks=[("off","A 硬赛璐璐"),("on2","B NPR 默认"),("thin","C NPR 细描边.45"),("no2","D NPR 无描边")]
box=(940,330,1090,560); w=box[2]-box[0]; h=box[3]-box[1]; s=4
out=Image.new("RGB",(w*4*s, h*s+26),(20,20,20)); d=ImageDraw.Draw(out)
for i,(k,lab) in enumerate(ks):
    t=Image.open(rf"D:\Evil Luce\import\npr_{k}.jpg").convert("RGB")
    out.paste(t.crop(box).resize((w*s,h*s),Image.LANCZOS),(i*w*s,26))
    d.text((i*w*s+8,8),lab,fill=(255,255,255))
out.save(r"D:\Evil Luce\import\npr_final2_ab.jpg",quality=95)
# 放大差异图：角色框内 off vs NPR 的 |Δ| ×6
a=np.array(Image.open(r"D:\Evil Luce\import\npr_off.jpg").convert("RGB")).astype(np.float32)
b=np.array(Image.open(r"D:\Evil Luce\import\npr_on2.jpg").convert("RGB")).astype(np.float32)
b2=np.array(Image.open(r"D:\Evil Luce\import\npr_no2.jpg").convert("RGB")).astype(np.float32)
f=(slice(330,690),slice(920,1075))
dd=np.abs(a-b).max(2)[f]; dd2=np.abs(a-b2).max(2)[f]
print("off→NPR   平均|Δ| %.2f  最大 %.0f  >8的像素 %.1f%%"%(dd.mean(),dd.max(),(dd>8).mean()*100))
print("off→NPR无描边 平均|Δ| %.2f  最大 %.0f  >8的像素 %.1f%%"%(dd2.mean(),dd2.max(),(dd2>8).mean()*100))
for nm,src in [("npr_diffmap.jpg",dd),("npr_diffmap_noline.jpg",dd2)]:
    v=np.clip(src*6,0,255).astype(np.uint8)
    Image.fromarray(v).resize((v.shape[1]*3,v.shape[0]*3),Image.NEAREST).save(rf"D:\Evil Luce\import\{nm}",quality=95)

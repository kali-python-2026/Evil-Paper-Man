import numpy as np
from PIL import Image, ImageDraw, ImageFont
box=(690,320,900,660)
a=np.asarray(Image.open(r"D:\Evil Luce\import\PD0_3_reset.png").convert("RGB").crop(box)).astype(np.int16)
b=np.asarray(Image.open(r"D:\Evil Luce\import\PD16_3_reset.png").convert("RGB").crop(box)).astype(np.int16)
# 找最佳整体位移（±12 px）让两张对齐
best=None
for dy in range(-12,13):
    for dx in range(-12,13):
        bs=np.roll(np.roll(b,dy,axis=0),dx,axis=1)
        d=np.abs(bs-a)[14:-14,14:-14].mean()
        if best is None or d<best[0]: best=(d,dx,dy)
print("最佳对齐位移 dx,dy =",best[1],best[2],"残差 %.2f"%best[0])
bs=np.roll(np.roll(b,best[2],axis=0),best[1],axis=1)
d=np.abs(bs-a).sum(axis=2)
print("差异>30 的像素 %d / %d"%(int((d>30).sum()), d.size))
vis=np.zeros_like(a); vis[...,0]=np.clip(d,0,255)
F=ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc",16)
S=4
out=Image.new("RGB",(a.shape[1]*S*2+12,a.shape[0]*S+28),(20,20,26)); dr=ImageDraw.Draw(out)
out.paste(Image.fromarray(a.astype(np.uint8)).resize((a.shape[1]*S,a.shape[0]*S),Image.NEAREST),(0,28))
out.paste(Image.fromarray(vis.astype(np.uint8)).resize((a.shape[1]*S,a.shape[0]*S),Image.NEAREST),(a.shape[1]*S+12,28))
dr.text((4,8),"PD0（左）| PD16 对齐后差异（红=变化）",fill=(235,235,235),font=F)
out.save(r"D:\Evil Luce\import\PD_diff.jpg",quality=92); print(out.size)

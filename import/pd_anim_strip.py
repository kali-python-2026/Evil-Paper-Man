import numpy as np
from PIL import Image, ImageDraw, ImageFont
g=Image.open(r"D:\Evil Luce\import\PD_engine_anim.gif")
fr=[]
for i in range(getattr(g,"n_frames",1)):
    g.seek(i); fr.append(g.convert("RGB").copy())
print("frames:",len(fr))
a=[np.asarray(f).astype(np.int16) for f in fr]
for i in range(1,len(a)):
    d=np.abs(a[i]-a[0]).sum(2)
    print(f"f{i:02d} vs f00: diff>30 {int((d>30).sum()):5d}  mean {d.mean():5.2f}")
# 拼 8 帧条
idx=[0,2,4,6,8,10,12,14]
w,h=fr[0].size; S=1
out=Image.new("RGB",(w*len(idx)+6*len(idx),h+26),(20,20,26)); d=ImageDraw.Draw(out)
F=ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc",16)
for k,i in enumerate(idx):
    x=k*(w+6); out.paste(fr[i],(x,26)); d.text((x+4,4),f"f{i}",fill=(235,235,235),font=F)
out.save(r"D:\Evil Luce\import\PD_anim_strip.jpg",quality=93); print(out.size)

from PIL import Image, ImageDraw
import numpy as np
ks=[("off","硬赛璐璐(默认)"),("on2","NPR 默认 floor .42"),("floor65","NPR floor .65"),("no2","NPR 无描边")]
box=(940,330,1090,560); w=box[2]-box[0]; h=box[3]-box[1]; s=4
im=[Image.open(rf"D:\Evil Luce\import\npr_{k}.jpg").convert("RGB") for k,_ in ks]
out=Image.new("RGB",(w*4*s, h*s+26),(20,20,20)); d=ImageDraw.Draw(out)
for i,(t,(k,lab)) in enumerate(zip(im,ks)):
    out.paste(t.crop(box).resize((w*s,h*s),Image.LANCZOS),(i*w*s,26))
    d.text((i*w*s+8,8),lab,fill=(255,255,255))
out.save(r"D:\Evil Luce\import\npr_final_ab.jpg",quality=95); print(out.size)

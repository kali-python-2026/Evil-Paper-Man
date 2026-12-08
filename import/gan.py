from PIL import Image
import numpy as np
im=Image.open(r"D:\Evil Luce\import\PD_engine_anim.gif")
frames=[]
try:
    while True:
        frames.append(im.convert("RGB").copy()); im.seek(im.tell()+1)
except EOFError: pass
print("frames",len(frames), frames[0].size)
A=np.asarray(frames[0]).astype(int)
for i in [4,8,12]:
    B=np.asarray(frames[i]).astype(int)
    d=np.abs(A-B).max(axis=2)
    ys,xs=np.where(d>10)
    print(i,"diff>10:",len(xs), "bbox", (xs.min(),ys.min(),xs.max(),ys.max()) if len(xs) else None)
# 抽 4 帧并排看
for i in [0,5,10]:
    frames[i].resize((frames[i].width*2,frames[i].height*2),Image.NEAREST).save(r"D:\Evil Luce\import\fr%d.png"%i)
a=Image.open(r"D:\Evil Luce\import\fr0.png"); b=Image.open(r"D:\Evil Luce\import\fr5.png"); c=Image.open(r"D:\Evil Luce\import\fr10.png")
out=Image.new("RGB",(a.width*3+24,a.height),(255,0,255))
out.paste(a,(0,0)); out.paste(b,(a.width+12,0)); out.paste(c,(a.width*2+24,0)); out.save(r"D:\Evil Luce\import\z_anim3.png")
print("ok",out.size)

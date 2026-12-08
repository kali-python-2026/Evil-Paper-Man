from PIL import Image
import os,time
src="D:/Evil Luce/OutPut/resources/Animation"; dst="D:/Evil Luce/OutPut/resources/Animation_720"
os.makedirs(dst,exist_ok=True)
t=time.time(); n=0; tot=0
for i in range(1,83):
    f=os.path.join(src,f"{i}.png")
    if not os.path.exists(f): continue
    im=Image.open(f).convert("RGB").resize((1280,720),Image.LANCZOS)
    o=os.path.join(dst,f"{i}.png"); im.save(o,optimize=True); tot+=os.path.getsize(o); n+=1
print("frames",n,"MB",round(tot/1048576,1),"sec",round(time.time()-t,1))

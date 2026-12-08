import numpy as np
from PIL import Image, ImageDraw
base=np.asarray(Image.open(r"D:\Evil Luce\x64\Release\textures\sdf_char_final.png").convert("RGBA")).astype(np.int16)
new =np.asarray(Image.open(r"D:\Evil Luce\x64\Release\textures\sdf_char_final_hand.png").convert("RGBA")).astype(np.int16)
CH=base.shape[0]//2
b=base[CH:,:,:]; n=new[CH:,:,:]
R,G,B,A=b[...,0],b[...,1],b[...,2],b[...,3]
red=(A>128)&(R>100)&(R-B>55)&(G<100)
warm=(n[...,3]>16)&(n[...,0]>195)&(n[...,2]>145)&((n[...,0]-n[...,2])>=12)&(n[...,1]>180)
viol=red&warm
# 分两个区：披肩尾（x<130）vs 腰侧绶带（x>=130）
for name,(x0,x1) in [("披肩长尾 x<130",(0,130)),("腰侧绶带 x>=130",(130,999))]:
    m=viol.copy(); m[:, :x0]=False; m[:, x1:]=False
    print(f"{name}: {int(m.sum())} px")
# 视觉差图
d=np.zeros((b.shape[0],b.shape[1],3),np.uint8)
d[...,0]=np.where(viol,255,0)          # 红=红被肤色盖
lost=(A>128)&(n[...,3]<=16)
d[...,1]=np.where(lost,255,0)          # 绿=露背景
img=Image.fromarray(d).convert("RGB")
bg=Image.new("RGB",img.size,(28,28,36))
bg=Image.blend(bg,Image.new("RGB",img.size,(60,60,72)),0.0)
comp=Image.new("RGB",img.size,(30,30,40)); comp.paste(bg,(0,0))
comp=Image.composite(img,comp,img.convert("L").point(lambda v:255 if v>0 else 0))
comp.resize((img.width*3,img.height*3),Image.NEAREST).save(r"D:\Evil Luce\import\rot_violmap.png")
print("violmap ->", img.size)

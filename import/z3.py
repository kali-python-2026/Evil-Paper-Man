from PIL import Image
box=(700,330,930,700)
names=[("LAYbody_0_front.png","body"),("LAYarm_0_front.png","body+arm"),("LAYfull_0_front.png","full")]
ims=[]
for f,_ in names:
    im=Image.open(r"D:\Evil Luce\import\\"+f).convert("RGB").crop(box)
    ims.append(im.resize((im.width*3,im.height*3),Image.NEAREST))
w=sum(i.width for i in ims)+24
c=Image.new("RGB",(w,max(i.height for i in ims)),(255,0,255))
x=0
for i in ims:
    c.paste(i,(x,0)); x+=i.width+12
c.save(r"D:\Evil Luce\import\z_3panel.png"); print("ok",c.size)

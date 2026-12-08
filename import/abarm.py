from PIL import Image
box=(740,360,940,560)
ims=[]
for f in ["A0.png","Am16.png","Apm16.png"]:
    im=Image.open(r"D:\Evil Luce\import\\"+f).convert("RGB").crop(box)
    ims.append(im.resize((im.width*6,im.height*6),Image.NEAREST))
c=Image.new("RGB",(sum(i.width for i in ims)+32,max(i.height for i in ims)),(255,0,255))
x=0
for i in ims: c.paste(i,(x,0)); x+=i.width+16
c.save(r"D:\Evil Luce\import\AB_arm.png"); print("ok",c.size)

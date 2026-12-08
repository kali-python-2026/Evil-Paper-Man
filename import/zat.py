from PIL import Image
box=(700,330,930,700)
ims=[]
for f in ["A0.png","T_armbody.png"]:
    im=Image.open(r"D:\Evil Luce\import\\"+f).convert("RGB").crop(box)
    ims.append(im.resize((im.width*4,im.height*4),Image.NEAREST))
c=Image.new("RGB",(sum(i.width for i in ims)+16,max(i.height for i in ims)),(255,0,255))
x=0
for i in ims: c.paste(i,(x,0)); x+=i.width+16
c.save(r"D:\Evil Luce\import\z_armtest.png"); print("ok")

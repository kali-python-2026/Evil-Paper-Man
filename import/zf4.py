from PIL import Image
box=(700,330,930,700)
items=[("ref/PD16_1_side.png","old(采样)"),("R0.png","new 0deg"),("R16.png","new -16 (+1)"),("Rm16.png","new -16 (-1)")]
ims=[]
for f,_ in items:
    im=Image.open(r"D:\Evil Luce\import\\"+f).convert("RGB").crop(box)
    ims.append(im.resize((int(im.width*3.2),int(im.height*3.2)),Image.NEAREST))
c=Image.new("RGB",(sum(i.width for i in ims)+48,max(i.height for i in ims)),(255,0,255))
x=0
for i in ims: c.paste(i,(x,0)); x+=i.width+16
c.save(r"D:\Evil Luce\import\z_final4.png"); print("ok",c.size)

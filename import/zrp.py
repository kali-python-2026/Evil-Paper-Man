from PIL import Image
box=(720,400,900,560); Z=7
outs=[]
for f in ["R640.png","R640m16.png"]:
    c=Image.open(r"D:\Evil Luce\import\\"+f).convert("RGB").crop(box)
    outs.append(c.resize((c.width*Z,c.height*Z),Image.NEAREST))
p=Image.new("RGB",(outs[0].width*2+12,outs[0].height),(255,0,255))
p.paste(outs[0],(0,0)); p.paste(outs[1],(outs[0].width+12,0))
p.save(r"D:\Evil Luce\import\z_r640_pair.png"); print(p.size)

from PIL import Image, ImageDraw
box=(700,330,890,650)
names=[("LCB","base 原始"),("LCY","-12° 摆臂 + 缎带")]
ims=[Image.open(rf"D:\Evil Luce\import\{n}_0_front.png").convert("RGB").crop(box) for n,_ in names]
w,h=ims[0].size; S=4
out=Image.new("RGB",(w*S*len(ims)+20*(len(ims)-1),h*S+34),(24,24,30))
d=ImageDraw.Draw(out)
for i,(im,(n,lab)) in enumerate(zip(ims,names)):
    x=i*(w*S+20)
    out.paste(im.resize((w*S,h*S),Image.NEAREST),(x,34))
    d.text((x+6,10),f"{n} {lab}",fill=(230,230,230))
out.save(r"D:\Evil Luce\import\LC_rot_engine.jpg",quality=92)
print(out.size)

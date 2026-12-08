from PIL import Image, ImageDraw, ImageFont
box=(700,330,890,650); S=4
F=ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc",16)
items=[("LCB","老路径（单块正片）"),("PD0","分件 0°"),("PD16","分件 −16°")]
ims=[Image.open(rf"D:\Evil Luce\import\{p}_3_reset.png").convert("RGB").crop(box) for p,_ in items]
w,h=ims[0].size
out=Image.new("RGB",(w*S*3+24,h*S+28),(22,22,28)); d=ImageDraw.Draw(out)
for i,(im,(p,lab)) in enumerate(zip(ims,items)):
    x=i*(w*S+12)
    out.paste(im.resize((w*S,h*S),Image.NEAREST),(x,28))
    d.text((x+4,8),f"{p} {lab}",fill=(235,235,235),font=F)
out.save(r"D:\Evil Luce\import\PD_reset_tri.jpg",quality=92)
print(out.size)


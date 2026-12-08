from PIL import Image, ImageDraw, ImageFont
box=(745,405,890,620); S=7
F=ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc",18)
items=[("PD0","0°"),("PD16","−16°")]
ims=[Image.open(rf"D:\Evil Luce\import\{p}_3_reset.png").convert("RGB").crop(box) for p,_ in items]
w,h=ims[0].size
out=Image.new("RGB",(w*S*2+14,h*S+30),(20,20,26)); d=ImageDraw.Draw(out)
for i,(im,(p,lab)) in enumerate(zip(ims,items)):
    x=i*(w*S+14)
    out.paste(im.resize((w*S,h*S),Image.NEAREST),(x,30))
    d.text((x+4,6),f"{p} {lab}",fill=(235,235,235),font=F)
out.save(r"D:\Evil Luce\import\PD_zoom.png"); print(out.size)

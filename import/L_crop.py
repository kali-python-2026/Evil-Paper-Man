from PIL import Image, ImageDraw
box=(930,335,1110,665); w=box[2]-box[0]; h=box[3]-box[1]; s=3
rows=[("0_front","正面"),("1_side","侧光"),("2_back","逆光")]
cols=[("T","旧硬赛璐璐"),("N","C 档 NPR 细描边")]
out=Image.new("RGB",(w*2*s, (h*s+26)*3),(18,18,18)); d=ImageDraw.Draw(out)
for r,(pos,plab) in enumerate(rows):
    for c,(pre,clab) in enumerate(cols):
        t=Image.open(rf"D:\Evil Luce\import\{pre}_{pos}.jpg").convert("RGB")
        y=r*(h*s+26)
        out.paste(t.crop(box).resize((w*s,h*s),Image.LANCZOS),(c*w*s,y+26))
        d.text((c*w*s+6,y+7),f"{plab} / {clab}",fill=(255,255,255))
out.save(r"D:\Evil Luce\import\NPR_light_ab.jpg",quality=95); print(out.size)

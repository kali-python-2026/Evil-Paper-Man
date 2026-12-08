from PIL import Image, ImageDraw
box=(930,335,1110,665); w=box[2]-box[0]; h=box[3]-box[1]; s=3
ks=["0_front","1_side","2_back","3_reset"]
out=Image.new("RGB",(w*4*s,h*s+24),(20,20,20)); d=ImageDraw.Draw(out)
for i,k in enumerate(ks):
    t=Image.open(rf"D:\Evil Luce\import\T_{k}.jpg").convert("RGB")
    out.paste(t.crop(box).resize((w*s,h*s),Image.LANCZOS),(i*w*s,24)); d.text((i*w*s+6,7),k,fill=(255,255,255))
out.save(r"D:\Evil Luce\import\T_ab.jpg",quality=95); print(out.size)

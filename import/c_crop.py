from PIL import Image, ImageDraw
box=(940,330,1090,560); w=box[2]-box[0]; h=box[3]-box[1]; s=4
ks=[("c_off","LUCE_NPR=0  旧硬赛璐璐+粗描边"),("c_default","默认 C 档  软 toon+细描边 .45")]
out=Image.new("RGB",(w*2*s,h*s+26),(20,20,20)); d=ImageDraw.Draw(out)
for i,(k,lab) in enumerate(ks):
    t=Image.open(rf"D:\Evil Luce\import\{k}.jpg").convert("RGB")
    out.paste(t.crop(box).resize((w*s,h*s),Image.LANCZOS),(i*w*s,26)); d.text((i*w*s+8,8),lab,fill=(255,255,255))
out.save(r"D:\Evil Luce\import\c_final.jpg",quality=95); print(out.size)

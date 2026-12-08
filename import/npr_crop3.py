from PIL import Image
ks=["off","hard","on2","soft"]
im=[Image.open(rf"D:\Evil Luce\import\npr_{k}.jpg") for k in ks]
box=(950,340,1050,470); w=box[2]-box[0]; h=box[3]-box[1]; s=4
out=Image.new("RGB",(w*4*s, h*s))
for i,t in enumerate(im):
    out.paste(t.crop(box).resize((w*s,h*s),Image.LANCZOS),(i*w*s,0))
out.save(r"D:\Evil Luce\import\npr_soft_ab.jpg",quality=95); print(out.size, ks)

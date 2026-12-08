from PIL import Image
im=[Image.open(rf"D:\Evil Luce\import\npr_{k}.jpg") for k in ["off","on","noline"]]
box=(950,340,1050,470)   # 头 + 肩 + 胸
w=box[2]-box[0]; h=box[3]-box[1]; s=5
out=Image.new("RGB",(w*3*s, h*s))
for i,t in enumerate(im):
    out.paste(t.crop(box).resize((w*s,h*s),Image.LANCZOS),(i*w*s,0))
out.save(r"D:\Evil Luce\import\npr_head4x.jpg",quality=95); print(out.size)

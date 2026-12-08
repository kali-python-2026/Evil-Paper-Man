from PIL import Image
im=[Image.open(rf"D:\Evil Luce\import\npr_{k}.jpg") for k in ["off","on","noline"]]
box=(920,330,1075,690)   # 八重神子本体（含少量背景）
w=box[2]-box[0]; h=box[3]-box[1]
out=Image.new("RGB",(w*3*2, h*2))
for i,t in enumerate(im):
    out.paste(t.crop(box).resize((w*2,h*2),Image.LANCZOS),(i*w*2,0))
out.save(r"D:\Evil Luce\import\npr_ab.jpg",quality=95)
print(out.size)

from PIL import Image, ImageDraw
import numpy as np
box=(740,330,1270,940)
pairs=[("sf_base0.jpg","sf_f0.jpg","layered 240 samples","final 1 sample"),
       ("dw_n80.jpg","sf_fn80.jpg","layered 90 view","final 90 view")]
W,H=box[2]-box[0],box[3]-box[1]
sheet=Image.new("RGB",(W*2,H*2+40),(255,255,255))
d=ImageDraw.Draw(sheet)
for row,(a,b,la,lb) in enumerate(pairs):
    ia=Image.open("D:/Evil Luce/import/"+a).convert("RGB").crop(box)
    ib=Image.open("D:/Evil Luce/import/"+b).convert("RGB").crop(box)
    sheet.paste(ia,(0,row*H+20*row)); sheet.paste(ib,(W,row*H+20*row))
    d.text((6,row*H+4+row*20-20),la,fill=(200,0,0)); d.text((W+6,row*H+4+row*20-20),lb,fill=(200,0,0))
sheet.save("D:/Evil Luce/import/sf_cmp.jpg",quality=92)
# 像素差（同机位）
x=np.asarray(Image.open("D:/Evil Luce/import/sf_base0.jpg").convert("RGB")).astype(np.int16)
y=np.asarray(Image.open("D:/Evil Luce/import/sf_f0.jpg").convert("RGB")).astype(np.int16)
d1=np.abs(x-y).mean(-1)
print("整图平均差",round(float(d1.mean()),2),">25 占比",round(float((d1>25).mean())*100,2),"%")
print(sheet.size)

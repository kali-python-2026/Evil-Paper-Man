from PIL import Image, ImageDraw
angs=[0,-12,-20]
box=(60,110,200,300)   # 肩到腰 8x
ims=[Image.open(rf"D:\Evil Luce\import\sw_{a}.png").convert("RGB") for a in angs]
w,h=ims[0].size
# 全图三联 3x
out=Image.new("RGB",(w*3,len(angs)*h),(24,24,30))
for i,im in enumerate(ims): out.paste(im,(i*w,0))
out.save(r"D:\Evil Luce\import\sw_tri.jpg",quality=90)
# 8x 局部：cell->3x 图上比例 3，所以 box*3
S=3
z=[im.crop((box[0]*S,box[1]*S,box[2]*S,box[3]*S)).resize(((box[2]-box[0])*6,(box[3]-box[1])*6),Image.NEAREST) for im in ims]
zw,zh=z[0].size
o2=Image.new("RGB",(zw*3+20,zh+30),(24,24,30)); d=ImageDraw.Draw(o2)
for i,(im,a) in enumerate(zip(z,angs)):
    o2.paste(im,(i*(zw+10),30)); d.text((i*(zw+10)+6,8),f"{a} deg",fill=(240,240,240))
o2.save(r"D:\Evil Luce\import\sw_zoom8.jpg",quality=92)
print(o2.size)

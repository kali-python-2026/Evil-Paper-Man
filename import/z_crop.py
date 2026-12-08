from PIL import Image
import numpy as np
box=(700,330,930,700)
for src,dst in [(r"D:\Evil Luce\import\ref\PD0_0_front.png","D:\Evil Luce\import\z_ref.png"),
                (r"D:\Evil Luce\import\NEW0_0_front.png","D:\Evil Luce\import\z_new.png")]:
    im=Image.open(src).convert("RGB").crop(box)
    im=im.resize((im.width*4,im.height*4),Image.NEAREST)
    im.save(dst)
    print(dst,im.size)
# 拼接左右
a=Image.open(r"D:\Evil Luce\import\z_ref.png"); b=Image.open(r"D:\Evil Luce\import\z_new.png")
w=a.width+b.width+12
c=Image.new("RGB",(w,max(a.height,b.height)),(255,0,255))
c.paste(a,(0,0)); c.paste(b,(a.width+12,0)); c.save(r"D:\Evil Luce\import\z_pair.png")
print("pair",c.size)

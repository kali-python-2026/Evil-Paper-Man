import numpy as np
from PIL import Image
a = Image.open(r"D:\Evil Luce\import\menu_fix2.jpg").convert("RGB").crop((140,100,400,320))
b = Image.open(r"D:\Evil Luce\import\menu_fix_full.jpg").convert("RGB").crop((140,100,400,320))
w,h = a.size
out = Image.new("RGB",(w*2+8,h),(255,0,0))
out.paste(a,(0,0)); out.paste(b,(w+8,0))
out = out.resize((out.width*2,out.height*2), Image.NEAREST)
out.save(r"D:\Evil Luce\import\btn_ab.jpg", quality=95)
print("ok",out.size)

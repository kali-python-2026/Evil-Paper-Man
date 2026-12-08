from PIL import Image
a=Image.open(r"D:\Evil Luce\import\hud_V320sdf.png"); b=Image.open(r"D:\Evil Luce\import\hud_V320.png")
out=Image.new("RGB",(a.width, a.height*2+8),(255,0,255))
out.paste(a,(0,0)); out.paste(b,(0,a.height+8))
out.save(r"D:\Evil Luce\import\z_hud_ab.png"); print(out.size)

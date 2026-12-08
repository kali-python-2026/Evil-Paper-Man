from PIL import Image
box=(700,330,930,700)
for src,dst in [(r"D:\Evil Luce\import\LAYbody_0_front.png","D:\Evil Luce\import\z_body.png")]:
    im=Image.open(src).convert("RGB").crop(box)
    im.resize((im.width*4,im.height*4),Image.NEAREST).save(dst)
print("ok")

from PIL import Image
im=Image.open(r"D:\Evil Luce\import\T_armbody.png").convert("RGB")
box=(750,330,920,650)
c=im.crop(box); W,H=c.size
c.resize((W*4,H*4),Image.NEAREST).save(r"D:\Evil Luce\import\z_armbody_zoom.png")
print(c.size)

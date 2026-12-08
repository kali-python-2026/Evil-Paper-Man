from PIL import Image
im=Image.open(r"D:\Evil Luce\import\R640.png")
im.crop((0,0,520,120)).resize((1040,240),Image.LANCZOS).save(r"D:\Evil Luce\import\z_hud1.png")
im.crop((1400,0,1920,140)).resize((1040,280),Image.LANCZOS).save(r"D:\Evil Luce\import\z_hud2.png")
print("ok")

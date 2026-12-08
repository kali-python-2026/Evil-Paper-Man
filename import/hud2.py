from PIL import Image
for f in ["V320.png","V320sdf.png"]:
    Image.open(r"D:\Evil Luce\import\\"+f).crop((0,1000,1000,1080)).resize((2000,160),Image.LANCZOS).save(r"D:\Evil Luce\import\hud_"+f)
print("ok")

from PIL import Image
im = Image.open(r"D:\Evil Luce\import\m24_up.jpg").convert("RGB")
im.crop((0,0,760,28)).resize((1520,56), Image.LANCZOS).save(r"D:\Evil Luce\import\m24_bar.png")
print("ok")

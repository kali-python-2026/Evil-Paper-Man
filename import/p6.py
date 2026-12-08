from PIL import Image
im = Image.open(r"D:\Evil Luce\import\probe6.jpg")
c = im.crop((255,200,480,640)).resize((450,880), Image.LANCZOS)
c.save(r"D:\Evil Luce\import\probe6_crop.png")
# 采样树干中轴上若干点的 RGB
for y in (250, 350, 450, 520, 580, 620):
    print(y, im.getpixel((360, y)))

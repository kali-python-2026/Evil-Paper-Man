from PIL import Image
im = Image.open(r"D:\Evil Luce\import\walk3.jpg")
c = im.crop((820,370,1290,490))
c = c.resize((c.width*2, c.height*2), Image.LANCZOS)
c.save(r"D:\Evil Luce\import\wild_dead.png")
print(c.size)

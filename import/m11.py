from PIL import Image
a=Image.open("D:/Evil Luce/import/menu_full.jpg").crop((8,8,1928,1088))
b=Image.open("D:/Evil Luce/import/menu_720.jpg").crop((8,8,1928,1088))
box=(820,430,1320,730)   # 1:1 像素，不放大
s=Image.new("RGB",(1000,300),(0,0,0))
s.paste(a.crop(box),(0,0)); s.paste(b.crop(box),(500,0))
s.save("D:/Evil Luce/import/menu_1to1.jpg",quality=96)
print("ok")

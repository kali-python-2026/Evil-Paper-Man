from PIL import Image
a=Image.open("D:/Evil Luce/import/menu_full.jpg").crop((8,8,1928,1088))
b=Image.open("D:/Evil Luce/import/menu_720.jpg").crop((8,8,1928,1088))
# 局部 4x 放大对比（挑中部细节区）
box=(700,300,1100,600)
za=a.crop(box).resize((800,600),Image.NEAREST); zb=b.crop(box).resize((800,600),Image.NEAREST)
s=Image.new("RGB",(1600,600),(0,0,0)); s.paste(za,(0,0)); s.paste(zb,(800,0))
s.save("D:/Evil Luce/import/menu_zoom.jpg",quality=95)
t=Image.new("RGB",(1920,1080)); t.paste(a.resize((960,540),Image.LANCZOS),(0,0)); t.paste(b.resize((960,540),Image.LANCZOS),(960,0))
t.save("D:/Evil Luce/import/menu_cmp.jpg",quality=93)
print("ok")

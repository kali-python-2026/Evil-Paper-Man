from PIL import Image, ImageDraw
names=[("fv0_0.jpg","vi0 正面"),("dw_n45.jpg","AZ-45 45视图"),("dw_n80.jpg","AZ-80 90视图"),("dw_p45.jpg","AZ+45 45镜像"),("dw_p80.jpg","AZ+80 90镜像"),("fv2_1.jpg","vi2 mir1")]
box=(700,320,1300,940)
tiles=[(Image.open("D:/Evil Luce/import/"+n).convert("RGB").crop(box),lab) for n,lab in names]
W,H=tiles[0][0].size
sheet=Image.new("RGB",(W*3,H*2),(255,255,255))
d=ImageDraw.Draw(sheet)
for i,(t,lab) in enumerate(tiles):
    x=(i%3)*W; y=(i//3)*H; sheet.paste(t,(x,y)); d.text((x+8,y+8),lab,fill=(255,255,255))
sheet.save("D:/Evil Luce/import/v90_final.jpg",quality=90)
print(sheet.size)

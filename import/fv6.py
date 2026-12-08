from PIL import Image, ImageDraw
names=[(f"fv{v}_{m}.jpg",f"vi{v} mir{m}") for v in (0,1,2) for m in (0,1)]
box=(740,340,1260,930)
tiles=[(Image.open("D:/Evil Luce/import/"+n).convert("RGB").crop(box),lab) for n,lab in names]
W,H=tiles[0][0].size
sheet=Image.new("RGB",(W*3,H*2),(255,255,255))
d=ImageDraw.Draw(sheet)
for i,(t,lab) in enumerate(tiles):
    x=(i%3)*W; y=(i//3)*H
    sheet.paste(t,(x,y)); d.text((x+8,y+8),lab,fill=(255,0,0))
sheet.save("D:/Evil Luce/import/fv6_sheet.jpg",quality=92)
print(sheet.size)

from PIL import Image
names=["v3_az0.jpg","v3_az45.jpg","v3_az78.jpg","v3_azn45.jpg"]
box=(680,330,1330,960)
tiles=[Image.open("D:/Evil Luce/import/"+n).convert("RGB").crop(box) for n in names]
W,H=tiles[0].size
sheet=Image.new("RGB",(W*4,H),(0,0,0))
for i,t in enumerate(tiles): sheet.paste(t,(i*W,0))
sheet.save("D:/Evil Luce/import/v3_sheet.jpg",quality=92)
print(sheet.size)

from PIL import Image
old = Image.open(r"D:\Evil Luce\import\old_btn.png").convert("RGB")
new = Image.open(r"D:\Evil Luce\import\menu_720_hover.jpg").convert("RGB")
# 同一块客户区 (150,80)-(500,380)；新截图客户区原点在 img (8,31)
a = old.crop((150,80,500,380))
b = new.crop((158,111,508,411))
w,h = a.size
out = Image.new("RGB",(w*2+10,h),(230,230,230))
out.paste(a,(0,0)); out.paste(b,(w+10,0))
out = out.resize((int(out.width*1.7),int(out.height*1.7)), Image.LANCZOS)
out.save(r"D:\Evil Luce\import\btn_before_after.jpg", quality=93)
print(out.size)

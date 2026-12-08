from PIL import Image
old = Image.open(r"D:\Evil Luce\import\old_btn.png").convert("RGB")
new = Image.open(r"D:\Evil Luce\import\menu_720_hover.jpg").convert("RGB")
a = old.crop((150,120,430,370))
b = new.crop((158,151,438,401))
w,h = a.size
out = Image.new("RGB",(w*2+10,h),(230,230,230))
out.paste(a,(0,0)); out.paste(b,(w+10,0))
out = out.resize((out.width*2,out.height*2), Image.LANCZOS)
out.save(r"D:\Evil Luce\import\btn_before_after.jpg", quality=93)
print(out.size)

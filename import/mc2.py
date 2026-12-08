from PIL import Image
IMP = r"D:\Evil Luce\import"
a = Image.open(rf"{IMP}\f_az25.jpg").crop((840, 470, 1040, 720))
b = Image.open(rf"{IMP}\f_azn25.jpg").crop((810, 450, 1010, 700))
fa = a.transpose(Image.FLIP_LEFT_RIGHT)
fb = b.transpose(Image.FLIP_LEFT_RIGHT)
w, h = 320, 400
sheet = Image.new("RGB", (w * 4 + 30, h + 20), (255, 255, 255))
for i, im in enumerate((a, fa, b, fb)):
    sheet.paste(im.resize((w, h), Image.LANCZOS), (10 + i * w, 10))
sheet.save(rf"{IMP}\mirror_check2.jpg", quality=94)
print("ok")

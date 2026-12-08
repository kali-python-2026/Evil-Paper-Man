from PIL import Image
IMP = r"D:\Evil Luce\import"
a = Image.open(rf"{IMP}\mir_0.jpg").crop((840, 400, 1060, 1010))
b = Image.open(rf"{IMP}\mir_1.jpg").crop((840, 400, 1060, 1010))
sheet = Image.new("RGB", (470, 640), (255, 255, 255))
sheet.paste(a, (10, 10))
sheet.paste(b, (240, 10))
sheet.save(rf"{IMP}\mir_ab.jpg", quality=94)
print("ok")

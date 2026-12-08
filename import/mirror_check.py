from PIL import Image
IMP = r'D:\Evil Luce\import'
# 头部区域：AZ+25 与 AZ-25，各出原图与水平翻转，四格并排
boxes = {'p': (855, 400, 1015, 600), 'n': (830, 380, 990, 580)}
a = Image.open(f'{IMP}\\f_az25.jpg').crop(boxes['p'])
b = Image.open(f'{IMP}\\f_azn25.jpg').crop(boxes['n'])
fa = a.transpose(Image.FLIP_LEFT_RIGHT)
fb = b.transpose(Image.FLIP_LEFT_RIGHT)
w, h = 330, 420
sheet = Image.new('RGB', (w * 4 + 30, h + 20), (255, 255, 255))
for i, im in enumerate((a, fa, b, fb)):
    sheet.paste(im.resize((w, h), Image.LANCZOS), (10 + i * w, 10))
sheet.save(f'{IMP}\\mirror_check.jpg', quality=94)
print('ok')

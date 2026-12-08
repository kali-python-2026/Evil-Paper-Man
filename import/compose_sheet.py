from PIL import Image
IMP = r'D:\Evil Luce\import'
# 角色区域裁剪：三角度并排
crops = []
for f, box in (('az_0.jpg', (620, 400, 1120, 1010)),
               ('f_az25.jpg', (640, 380, 1120, 1010)),
               ('f_az50.jpg', (640, 380, 1120, 1010))):
    crops.append(Image.open(f'{IMP}\\{f}').crop(box))
W = sum(c.width for c in crops)
H = max(c.height for c in crops)
sheet = Image.new('RGB', (W, H), (255, 255, 255))
x = 0
for c in crops:
    sheet.paste(c, (x, 0))
    x += c.width
sheet.save(f'{IMP}\\views_three.jpg', quality=92)

# 白腿修复前后（az_25 旧 vs f_az25 新）的腿部放大
a = Image.open(f'{IMP}\\az_25.jpg').crop((800, 730, 940, 960)).resize((280, 460), Image.LANCZOS)
b = Image.open(f'{IMP}\\f_az25.jpg').crop((800, 730, 940, 960)).resize((280, 460), Image.LANCZOS)
sheet2 = Image.new('RGB', (600, 480), (255, 255, 255))
sheet2.paste(a, (10, 10))
sheet2.paste(b, (310, 10))
sheet2.save(f'{IMP}\\leg_fix.jpg', quality=94)
print('ok')

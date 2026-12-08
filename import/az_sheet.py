from PIL import Image, ImageDraw
azs = [0, 22, 45, 68, 90, 180]
crop = (780, 380, 1160, 1110)  # 角色区域
tw, th = 380, 730
per = 3
out = Image.new('RGB', (tw * per, th * 2), (20, 20, 24))
d = ImageDraw.Draw(out)
for n, az in enumerate(azs):
    im = Image.open(rf'D:\Evil Luce\import\az{az}.jpg').convert('RGB').crop(crop)
    x, y = (n % per) * tw, (n // per) * th
    out.paste(im, (x, y))
    d.text((x + 8, y + 8), f'AZ {az}', fill=(255, 255, 0))
out.resize((tw * per // 2, th), Image.LANCZOS).save(r'D:\Evil Luce\import\az_sheet.png')
print('ok')

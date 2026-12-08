from PIL import Image, ImageDraw
azs = [0, 15, 25, 40, 60, 80, 90, 110, 180]
crop = (700, 330, 1200, 1115)
cw, ch = crop[2] - crop[0], crop[3] - crop[1]
per = 3
out = Image.new('RGB', (cw * per, ch * 3), (20, 20, 24))
d = ImageDraw.Draw(out)
for n, az in enumerate(azs):
    im = Image.open(rf'D:\Evil Luce\import\az{az}.jpg').convert('RGB').crop(crop)
    x, y = (n % per) * cw, (n // per) * ch
    out.paste(im, (x, y))
    d.rectangle((x + 4, y + 4, x + 92, y + 30), fill=(0, 0, 0))
    d.text((x + 10, y + 10), f'AZ {az}', fill=(255, 255, 0))
out.resize((cw * per * 2 // 3, ch * 2), Image.LANCZOS).save(r'D:\Evil Luce\import\az_sheet2.png')
print(out.size)

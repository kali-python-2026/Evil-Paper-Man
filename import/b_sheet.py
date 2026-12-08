from PIL import Image, ImageDraw
azs = [0, 20, 30, 35, 40, 45, 50, 60]
crop = (620, 330, 1180, 1115)
cw, ch = crop[2] - crop[0], crop[3] - crop[1]
per = 4
out = Image.new('RGB', (cw * per, ch * 2), (18, 18, 22))
d = ImageDraw.Draw(out)
for n, az in enumerate(azs):
    im = Image.open(rf'D:\Evil Luce\import\b{az}.jpg').convert('RGB').crop(crop)
    x, y = (n % per) * cw, (n // per) * ch
    out.paste(im, (x, y))
    d.rectangle((x + 2, y + 2, x + 74, y + 24), fill=(0, 0, 0))
    d.text((x + 8, y + 8), f'{az}', fill=(255, 255, 0))
out.resize((cw * per * 2 // 3, ch * 2 * 2 // 3), Image.LANCZOS).save(r'D:\Evil Luce\import\b_sheet.png')
print(out.size)

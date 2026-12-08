from PIL import Image, ImageDraw
cases = [(40, '0'), (40, '1'), (40, '2'), (0, '1'), (0, '2')]
crop = (620, 330, 1180, 1115)
cw, ch = crop[2] - crop[0], crop[3] - crop[1]
out = Image.new('RGB', (cw * len(cases), ch), (18, 18, 22))
d = ImageDraw.Draw(out)
for n, (az, fv) in enumerate(cases):
    im = Image.open(rf'D:\Evil Luce\import\f{az}_{fv}.jpg').convert('RGB').crop(crop)
    out.paste(im, (n * cw, 0))
    d.rectangle((n * cw + 2, 2, n * cw + 150, 26), fill=(0, 0, 0))
    d.text((n * cw + 8, 8), f'AZ{az} VI{fv}', fill=(255, 255, 0))
out.resize((cw * len(cases) // 2, ch // 2), Image.LANCZOS).save(r'D:\Evil Luce\import\f_sheet.png')
print(out.size)

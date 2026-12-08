from PIL import Image, ImageDraw

BOX = (470, 455, 1010, 585)      # 金矿带所在的同机位区域
SCALE = 2

def cut(path, label):
    im = Image.open(path).convert('RGB').crop(BOX)
    im = im.resize((im.width * SCALE, im.height * SCALE), Image.NEAREST)
    bar = Image.new('RGB', (im.width, 26), (24, 24, 24))
    d = ImageDraw.Draw(bar)
    d.text((8, 7), label, fill=(235, 235, 235))
    out = Image.new('RGB', (im.width, im.height + bar.height), (24, 24, 24))
    out.paste(bar, (0, 0))
    out.paste(im, (0, bar.height))
    return out

before = cut(r'D:\Evil Luce\import\contour_final.png', 'BEFORE  (gold top = rigid grid cells, grass/dirt = contour)')
after = cut(r'D:\Evil Luce\import\gold_after_spawn.png', 'AFTER   (gold top = contour too)')

gap = Image.new('RGB', (before.width, 10), (24, 24, 24))
total = Image.new('RGB', (before.width, before.height + gap.height + after.height), (24, 24, 24))
total.paste(before, (0, 0))
total.paste(gap, (0, before.height))
total.paste(after, (0, before.height + gap.height))
total.save(r'D:\Evil Luce\import\gold_ab.png')
print(total.size)

from PIL import Image
a = Image.open(r'D:\Evil Luce\import\gold_after_spawn.png').convert('RGB')
b = Image.open(r'D:\Evil Luce\import\cull_spawn.png').convert('RGB')
box = (500, 460, 820, 540)
ca = a.crop(box).resize((320*4, 80*4), Image.NEAREST)
cb = b.crop(box).resize((320*4, 80*4), Image.NEAREST)
out = Image.new('RGB', (320*4, 80*8+8), (20,20,20))
out.paste(ca, (0,0)); out.paste(cb, (0, 80*4+8))
out.save(r'D:\Evil Luce\import\cull_pair.png')
for p in [(560,500),(600,505),(640,510),(700,515),(760,520)]:
    print(p, a.getpixel(p), b.getpixel(p))

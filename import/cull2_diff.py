from PIL import Image, ImageChops

def stat(pa, pb, label):
    a = Image.open(pa).convert('RGB'); b = Image.open(pb).convert('RGB')
    box = (0, 40, a.width, 940)
    d = ImageChops.difference(a.crop(box), b.crop(box)).convert('L')
    h = d.histogram(); t = sum(h)
    print(label, 'diff>=16', f'{sum(h[16:])/t*100:.3f}%', 'diff>=32', f'{sum(h[32:])/t*100:.3f}%')

stat(r'D:\Evil Luce\import\cull_spawn.png', r'D:\Evil Luce\import\cull_spawn_b.png', 'noise floor (two shots, same build)')
stat(r'D:\Evil Luce\import\cull_spawn.png', r'D:\Evil Luce\import\cull2_spawn.png', 'bottom faces removed vs kept')

a = Image.open(r'D:\Evil Luce\import\cull_spawn.png').convert('RGB')
b = Image.open(r'D:\Evil Luce\import\cull2_spawn.png').convert('RGB')
d = ImageChops.difference(a.crop((0,40,a.width,940)), b.crop((0,40,b.width,940)))
d.point(lambda v: min(255, v*6)).save(r'D:\Evil Luce\import\cull2_diff.png')

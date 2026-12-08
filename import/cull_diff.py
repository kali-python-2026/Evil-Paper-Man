from PIL import Image, ImageChops

a = Image.open(r'D:\Evil Luce\import\gold_after_spawn.png').convert('RGB')   # 剔除前
b = Image.open(r'D:\Evil Luce\import\cull_spawn.png').convert('RGB')         # 剔除后
print('size', a.size, b.size)

# 去掉顶部标题栏/状态条与底部状态条，只比 3D 画面
box = (0, 40, a.width, 940)
a2 = a.crop(box); b2 = b.crop(box)
d = ImageChops.difference(a2, b2)
hist = d.convert('L').histogram()
total = sum(hist)
nonzero = total - hist[0]
big = sum(hist[16:])
print('pixels', total, 'diff>0', nonzero, f'{nonzero/total*100:.3f}%', 'diff>=16', big, f'{big/total*100:.3f}%')

# 差异集中在哪儿（分块统计）
import itertools
W, H = a2.size
gs = 8
for gy in range(gs):
    row = []
    for gx in range(gs):
        c = d.crop((gx*W//gs, gy*H//gs, (gx+1)*W//gs, (gy+1)*H//gs)).convert('L')
        hh = c.histogram()
        nz = sum(hh[4:]) / max(1, sum(hh))
        row.append(f'{nz*100:5.1f}')
    print(' '.join(row))

# 输出差异放大图（差异 ×6）
amp = d.point(lambda v: min(255, v * 6))
amp.save(r'D:\Evil Luce\import\cull_diff.png')

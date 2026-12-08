from PIL import Image
import statistics

# 新图：金矿带状区域
im = Image.open(r'D:\Evil Luce\import\gold_w3.png').convert('RGB')
crop = im.crop((0, 420, 620, 640)).resize((620 * 3, 220 * 3), Image.NEAREST)
crop.save(r'D:\Evil Luce\import\gold_edge_zoom.png')

# 取一块纯金区的平均色
def avg(img, box):
    c = img.crop(box)
    px = list(c.getdata())
    return tuple(round(sum(p[i] for p in px) / len(px)) for i in range(3))

print('new gold patch', avg(im, (20, 470, 120, 520)))
print('new dirt patch', avg(im, (200, 520, 300, 560)))

# 旧图：改金之前（contour_final.png）找金区
old = Image.open(r'D:\Evil Luce\import\contour_final.png').convert('RGB')
print('old gold patch', avg(old, (1420, 500, 1520, 520)))

from PIL import Image
import numpy as np
def L(n):
    return np.asarray(Image.open("D:/Evil Luce/import/%s.jpg" % n).convert("RGB")).astype(np.float32)
a = L("m16_front"); b = L("m16_up"); c = L("m16_down")
box = (700, 340, 920, 720)
for nm, x in (("up", b), ("down", c)):
    d = np.abs(a[box[1]:box[3], box[0]:box[2]] - x[box[1]:box[3], box[0]:box[2]]).mean()
    print(nm, "角色区平均差 %.2f" % d)
d2 = np.abs(b[box[1]:box[3], box[0]:box[2]] - c[box[1]:box[3], box[0]:box[2]]).mean()
print("up vs down 平均差 %.2f" % d2)
# 角色包围盒（非草色/非天空）
def bbox(im):
    r = im[340:760, 660:960]
    m = ~(((r[:, :, 1] > 90) & (r[:, :, 1] > r[:, :, 2] + 25)) | ((r[:, :, 2] > 150) & (r[:, :, 1] > 120)))
    ys, xs = np.where(m)
    return (xs.min() + 660, ys.min() + 340, xs.max() + 660, ys.max() + 340)
for nm, im in (("front", a), ("up", b), ("down", c)):
    x0, y0, x1, y1 = bbox(im)
    print(nm, "bbox", x0, y0, x1, y1, "高", y1 - y0, "宽", x1 - x0)

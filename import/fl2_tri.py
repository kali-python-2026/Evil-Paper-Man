"""FL2 三列拼图：原明暗贴图 | 纯色贴图+硬赛璐璐 | 纯色贴图+NPR"""
from PIL import Image
box = (900, 310, 1140, 700)
src = {"MG": "原贴图", "FL2": "纯色"}
rows = []
for t in ("0_front", "1_side", "2_back"):
    ims = [Image.open(rf"D:\Evil Luce\import\MG_{t}_off.png").crop(box),
           Image.open(rf"D:\Evil Luce\import\FL2_{t}_off.png").crop(box),
           Image.open(rf"D:\Evil Luce\import\FL2_{t}_on.png").crop(box)]
    w, h = ims[0].size
    row = Image.new("RGB", (w * 3 + 12, h), (255, 255, 255))
    for i, im in enumerate(ims):
        row.paste(im, (i * (w + 6), 0))
    rows.append(row)
w = rows[0].width
h = sum(r.height for r in rows) + 16
out = Image.new("RGB", (w, h), (255, 255, 255))
y = 0
for r in rows:
    out.paste(r, (0, y)); y += r.height + 8
out.resize((int(w * 1.25), int(h * 1.25))).save(r"D:\Evil Luce\import\FL2_tri.jpg", quality=92)
print(out.size)

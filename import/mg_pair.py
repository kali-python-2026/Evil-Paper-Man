from PIL import Image
box = (900, 310, 1140, 700)
rows = []
for t in ("0_front", "1_side", "2_back"):
    a = Image.open(rf"D:\Evil Luce\import\MG_{t}_off.png").crop(box)
    b = Image.open(rf"D:\Evil Luce\import\MG_{t}_on.png").crop(box)
    w, h = a.size
    row = Image.new("RGB", (w * 2 + 6, h), (255, 255, 255))
    row.paste(a, (0, 0)); row.paste(b, (w + 6, 0))
    rows.append(row)
w = max(r.size[0] for r in rows); h = sum(r.size[1] for r in rows) + 2 * 8
out = Image.new("RGB", (w, h), (255, 255, 255))
y = 0
for r in rows:
    out.paste(r, (0, y)); y += r.size[1] + 8
out = out.resize((int(out.size[0] * 1.4), int(out.size[1] * 1.4)))
out.save(r"D:\Evil Luce\import\MG_pair.jpg", quality=93)
print(out.size)

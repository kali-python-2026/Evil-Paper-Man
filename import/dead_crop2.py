from PIL import Image
im = Image.open(r"D:\Evil Luce\import\dead_f.jpg")
# 只取三棵树的树干下半段（苔藓区）+ 断口区
crops = [(255,230,480,620), (880,215,1010,560), (1170,230,1350,575)]
tiles = [im.crop(c) for c in crops]
h = 430
rs = [t.resize((int(t.width*h/t.height), h), Image.LANCZOS) for t in tiles]
W = sum(r.width for r in rs) + 12*(len(rs)-1)
out = Image.new("RGB", (W, h), (255,255,255))
x = 0
for r in rs:
    out.paste(r, (x,0)); x += r.width + 12
out.save(r"D:\Evil Luce\import\dead_zoom2.png")
print(out.size)

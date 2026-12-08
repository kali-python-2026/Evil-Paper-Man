from PIL import Image
im = Image.open(r"D:\Evil Luce\import\dead_h.jpg")
crops = [(255,230,480,650), (880,205,1000,590), (1165,215,1350,600)]
tiles = [im.crop(c) for c in crops]
h = 460
rs = [t.resize((int(t.width*h/t.height), h), Image.LANCZOS) for t in tiles]
W = sum(r.width for r in rs) + 12*(len(rs)-1)
out = Image.new("RGB", (W, h), (255,255,255))
x = 0
for r in rs:
    out.paste(r, (x,0)); x += r.width + 12
out.save(r"D:\Evil Luce\import\dead_zoom4.png")
print(out.size)

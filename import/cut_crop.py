from PIL import Image
im = Image.open(r"D:\Evil Luce\import\dead_h.jpg")
crops = [(300,225,470,330), (1170,235,1345,330), (895,205,960,300)]
tiles = [im.crop(c) for c in crops]
h = 260
rs = [t.resize((int(t.width*h/t.height), h), Image.LANCZOS) for t in tiles]
W = sum(r.width for r in rs) + 10*(len(rs)-1)
out = Image.new("RGB", (W, h), (255,255,255))
x = 0
for r in rs:
    out.paste(r, (x,0)); x += r.width + 10
out.save(r"D:\Evil Luce\import\cut_zoom.png")
print(out.size)

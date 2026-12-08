from PIL import Image
im = Image.open(r"D:\Evil Luce\import\dead_e.jpg")
crops = [(250,180,520,640), (900,170,1090,580), (1140,200,1390,580)]
tiles = [im.crop(c) for c in crops]
# 统一高度后横排
h = 420
rs = [t.resize((int(t.width*h/t.height), h), Image.LANCZOS) for t in tiles]
W = sum(r.width for r in rs) + 12*(len(rs)-1)
out = Image.new("RGB", (W, h), (255,255,255))
x = 0
for r in rs:
    out.paste(r, (x,0)); x += r.width + 12
out.save(r"D:\Evil Luce\import\dead_zoom.png")
print(out.size)

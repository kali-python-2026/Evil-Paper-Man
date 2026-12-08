from PIL import Image
names = ["m16_front", "m16_up", "m16_down", "m15_up"]
tiles = []
for n in names:
    im = Image.open("D:/Evil Luce/import/%s.jpg" % n).crop((740, 360, 880, 560)).resize((420, 600), Image.LANCZOS)
    tiles.append(im)
W = 420 * len(tiles) + 8 * len(tiles)
out = Image.new("RGB", (W, 600), (255, 255, 255))
for i, im in enumerate(tiles):
    out.paste(im, (i * (420 + 8), 0))
out.save("D:/Evil Luce/import/m16_head.png")
print("ok")

from PIL import Image
im = []
for tag, box in [("0_default", (880, 300, 1120, 700)), ("5_side", (880, 300, 1120, 700))]:
    for m in ("off", "on"):
        p = rf"D:\Evil Luce\import\MQ_{tag}_{m}.png"
        im.append(Image.open(p).crop(box))
w, h = im[0].size
out = Image.new("RGB", (w * 2, h * 2))
out.paste(im[0], (0, 0)); out.paste(im[1], (w, 0))
out.paste(im[2], (0, h)); out.paste(im[3], (w, h))
out = out.resize((int(w * 2 * 1.6), int(h * 2 * 1.6)))
out.save(r"D:\Evil Luce\import\MQ_pair.jpg", quality=92)
print("ok", out.size)

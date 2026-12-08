from PIL import Image, ImageDraw, ImageFont

FONT = ImageFont.truetype("C:/Windows/Fonts/msyh.ttc", 26)

src = Image.open("dead_close.jpg").convert("RGB")
CROPS = [
    ((360, 130, 700, 660), "白骨化（tint 0.72/0.67/0.58）"),
    ((870, 160, 1210, 640), "刚枯死（tint 0.50/0.42/0.33）"),
    ((1200, 180, 1540, 620), "炭化（tint 0.16/0.15/0.15）"),
]
SCALE = 1.15
tw, th = 380, 560
pad, label_h = 18, 44

W = pad * 3 + tw * 3
H = pad * 2 + label_h + th
out = Image.new("RGB", (W, H), (18, 20, 26))
d = ImageDraw.Draw(out)

x = pad
for box, label in CROPS:
    im = src.crop(box)
    im = im.resize((tw, th), Image.LANCZOS)
    d.text((x, pad), label, font=FONT, fill=(235, 238, 245))
    out.paste(im, (x, pad + label_h))
    x += tw + pad

out.save("dead_tree_states.png")
print("saved", out.size)

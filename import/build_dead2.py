from PIL import Image, ImageDraw, ImageFont
FONT = ImageFont.truetype("C:/Windows/Fonts/msyh.ttc", 26)
src = Image.open("dead_close2.jpg").convert("RGB")
CROPS = [
    ((270, 100, 660, 620), "白骨化 0.68/0.63/0.55"),
    ((880, 130, 1300, 590), "刚枯死 0.50/0.42/0.33"),
    ((1240, 180, 1620, 540), "炭化 0.16/0.15/0.15"),
]
tw, th = 400, 520
pad, label_h = 18, 46
W = pad * 3 + tw * 3
H = pad * 2 + label_h + th
out = Image.new("RGB", (W, H), (18, 20, 26))
d = ImageDraw.Draw(out)
x = pad
for box, label in CROPS:
    im = src.crop(box).resize((tw, th), Image.LANCZOS)
    d.text((x, pad), label, font=FONT, fill=(235, 238, 245))
    out.paste(im, (x, pad + label_h))
    x += tw + pad
out.save("dead_tree_states2.png")
print("saved", out.size)

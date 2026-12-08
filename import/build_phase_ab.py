from PIL import Image, ImageDraw, ImageFont

FONT = ImageFont.truetype("C:/Windows/Fonts/msyh.ttc", 24)

ROWS = [
    ("phase18.jpg",        "日长 1200 秒（20 分钟）载入存档 4 → 第2天 18:00"),
    ("day300_phase18.jpg", "日长 300 秒（5 分钟）同一存档再载入 → 依然 第2天 18:00"),
]
BOX = (1520, 78, 1800, 168)
NOTE = "存档写的是 day=2 / phase=0.75；钟点只由 phase×24 决定，改日长不挪钟点"

w, h = 300, 96
pad, label_h, note_h = 24, 40, 42

probe = ImageDraw.Draw(Image.new("RGB", (1, 1)))
label_w = max(probe.textlength(l, font=FONT) for _, l in ROWS)
W = int(max(label_w, NOTE and probe.textlength(NOTE, font=FONT)) + pad * 2)
H = pad * 2 + (label_h + h) * len(ROWS) + note_h

out = Image.new("RGB", (W, H), (18, 20, 26))
d = ImageDraw.Draw(out)

y = pad
for fn, label in ROWS:
    d.text((pad, y), label, font=FONT, fill=(235, 238, 245))
    y += label_h
    im = Image.open(fn).convert("RGB")
    out.paste(im.crop(BOX).resize((w - 10, h - 6), Image.LANCZOS), (pad, y))
    y += h

d.text((pad, y + 8), NOTE, font=FONT, fill=(150, 190, 245))
out.save("day_length_free_ab.png")
print("saved", out.size)

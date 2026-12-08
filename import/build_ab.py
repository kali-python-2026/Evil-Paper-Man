from PIL import Image, ImageDraw, ImageFont

FONT = ImageFont.truetype("C:/Windows/Fonts/msyh.ttc", 26)

# (文件, 说明)
ROWS = [
    ("panel1.jpg", "存档时：第1天 01:22（暂停）  HP 90"),
    ("before_load.jpg", "继续玩了 25 秒：第1天 02:23  HP 已回满 100"),
    ("after_load.jpg", "读档后：时间回到 01:22，HP 回到 90"),
]
HP_BOX = (40, 40, 690, 132)
CLOCK_BOX = (1520, 78, 1800, 168)

row_h = 110
col_w = 660 + 20 + 300
pad = 24
label_h = 40
W = pad * 2 + col_w
H = pad * 2 + (row_h + label_h) * len(ROWS)

out = Image.new("RGB", (W, H), (18, 20, 26))
d = ImageDraw.Draw(out)

y = pad
for fn, label in ROWS:
    d.text((pad, y), label, font=FONT, fill=(235, 238, 245))
    y += label_h
    im = Image.open(fn).convert("RGB")
    hp = im.crop(HP_BOX).resize((650, row_h - 10), Image.LANCZOS)
    ck = im.crop(CLOCK_BOX).resize((280, row_h - 10), Image.LANCZOS)
    out.paste(hp, (pad, y))
    out.paste(ck, (pad + 650 + 20, y))
    y += row_h

out.save("save_world_hp_ab.png")
print("saved save_world_hp_ab.png", out.size)

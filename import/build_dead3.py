from PIL import Image, ImageDraw, ImageFont
F = ImageFont.truetype("C:/Windows/Fonts/msyh.ttc", 30)
FB = ImageFont.truetype("C:/Windows/Fonts/msyh.ttc", 44)

def sheet(src, out_name, crops):
    s = Image.open(src).convert("RGB")
    tw, th, pad, lh = 420, 520, 16, 44
    W = pad*3 + tw*3; H = pad*2 + lh + th
    o = Image.new("RGB", (W, H), (16, 18, 24)); d = ImageDraw.Draw(o)
    x = pad
    for box, label in crops:
        o.paste(s.crop(box).resize((tw, th), Image.LANCZOS), (x, pad+lh))
        d.text((x, pad), label, font=F, fill=(238,240,246)); x += tw+pad
    o.save(out_name); return o.size

C3 = [((280,100,650,610), "白骨化  暗面冷灰"), ((880,130,1300,590), "刚枯死  苔藓在根"), ((1250,190,1600,540), "炭化  断口不再发白")]
print(sheet("dead_close3.jpg", "dead_tree_states3.png", C3))

# v1 / v3 整帧对照
def stack(a, b, out, la, lb):
    ia = Image.open(a).convert("RGB"); ib = Image.open(b).convert("RGB")
    w = 1240
    ia = ia.resize((w, int(ia.height*w/ia.width)), Image.LANCZOS)
    ib = ib.resize((w, int(ib.height*w/ib.width)), Image.LANCZOS)
    pad, lh = 14, 48
    H = pad*2 + lh*2 + ia.height + ib.height
    o = Image.new("RGB", (w+pad*2, H), (16,18,24)); d = ImageDraw.Draw(o)
    d.text((pad, pad), la, font=FB, fill=(255,150,150))
    o.paste(ia, (pad, pad+lh))
    y = pad+lh+ia.height
    d.text((pad, y+4), lb, font=FB, fill=(150,230,170))
    o.paste(ib, (pad, y+lh+8))
    o.save(out); return o.size

print(stack("dead_close.jpg", "dead_close3.jpg", "dead_ab.png", "v1：枝粗短像砍掉的手指", "v3：枝细长、暗面冷、断口按 tint 走"))

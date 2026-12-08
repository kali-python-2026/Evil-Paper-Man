from PIL import Image, ImageDraw, ImageFont
F = ImageFont.truetype("C:/Windows/Fonts/msyh.ttc", 34)
items = [("undo_a_nopanel.jpg", "① 刚进游戏：没有撤销按钮"),
         ("undo_b_panel.jpg",  "② 点齿轮：面板 + 撤销按钮一起出现"),
         ("undo_c_hidden.jpg", "③ 再点齿轮：两者一起收起")]
w, pad, lh = 900, 14, 44
ims = []
for f, _ in items:
    im = Image.open(f).convert("RGB")
    ims.append(im.resize((w, int(im.height * w / im.width)), Image.LANCZOS))
H = pad + sum(pad + lh + i.height for i in ims)
o = Image.new("RGB", (w + pad*2, H), (16, 18, 24)); d = ImageDraw.Draw(o)
y = pad
for (f, label), im in zip(items, ims):
    d.text((pad, y), label, font=F, fill=(240, 242, 248)); y += lh
    o.paste(im, (pad, y)); y += im.height + pad
o.save("undo_ab.png"); print(o.size)

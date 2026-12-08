from PIL import Image, ImageDraw, ImageFont
import numpy as np

f = "C:/Windows/Fonts/msyh.ttc"
names = [("m22_mid", "平视 φ=0"), ("m22_up", "仰视 φ=+30°"), ("m22_down", "俯视 φ=−30°")]
box = (700, 60, 1300, 1050)
tiles = []
for n, lab in names:
    im = Image.open("D:/Evil Luce/import/%s.jpg" % n).crop(box)
    tiles.append((im.resize((380, 628), Image.LANCZOS), lab))

W = 380 * 3 + 14 * 4
H = 628 + 46 + 14
out = Image.new("RGB", (W, H), (18, 18, 22))
d = ImageDraw.Draw(out)
ft = ImageFont.truetype(f, 24)
for i, (im, lab) in enumerate(tiles):
    x = 14 + i * (380 + 14)
    out.paste(im, (x, 14))
    d.text((x, 14 + 628 + 8), lab, font=ft, fill=(238, 238, 238))
out.save("D:/Evil Luce/import/m22_three.png")

# 量角色在屏幕上的像素高度（按"非背景"掩码估）
for n, lab in names:
    im = np.asarray(Image.open("D:/Evil Luce/import/%s.jpg" % n).convert("RGB")).astype(np.int16)
    reg = im[60:1080, 620:1200]
    sky = (reg[:, :, 2] > reg[:, :, 1] + 18) & (reg[:, :, 2] > 150)
    grass = (reg[:, :, 1] > reg[:, :, 0] + 10) & (reg[:, :, 1] > 80)
    m = ~(sky | grass)
    ys, xs = np.where(m)
    if len(ys):
        print(lab, "角色像素高 %d 宽 %d" % (ys.max() - ys.min(), xs.max() - xs.min()))

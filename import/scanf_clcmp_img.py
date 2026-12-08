# -*- coding: utf-8 -*-
import os, glob
from PIL import Image, ImageDraw, ImageFont

OUT = r"D:\Evil Luce\import"
CP = r"D:\Evil Luce\x64\Release"
FONT = r"D:\Evil Luce\x64\Release\OutPut\resources\Font\SmileySans-Oblique.ttf"

shots = []
for f in ["clc_01_ref.png", "clc_02_both.png"]:
    im = Image.open(os.path.join(OUT, f)).convert("RGB")
    shots.append(im.crop((8 + 252 - 60, 39 + 50 - 20, 8 + 252 + int(1000 * 0.878) + 60, 39 + 50 + int(1000 * 0.878) + 40)))
exp = Image.open(os.path.join(CP, "OutPut", "parts", "part_20261206_141824.png")).convert("RGBA")
bg = Image.new("RGBA", exp.size, (28, 30, 36, 255))
bg.alpha_composite(exp)
shots.append(bg.convert("RGB"))

H = 620
def fit(im):
    return im.resize((int(im.width * H / im.height), H), Image.LANCZOS)
shots = [fit(s) for s in shots]
fnt = ImageFont.truetype(FONT, 22)
titles = ["1  只载入参考图", "2  再载入画布（同位：画布像素优先）", "3  导出 PNG（不含参考图）"]
W = sum(s.width for s in shots) + 24
out = Image.new("RGB", (W, H + 44), (22, 24, 28))
d = ImageDraw.Draw(out)
x = 0
for s, t in zip(shots, titles):
    out.paste(s, (x, 44))
    d.text((x + 6, 10), t, font=fnt, fill=(235, 236, 240))
    x += s.width + 12
out.save(os.path.join(OUT, "cl_cmp.png"))
print("ok", out.size)

from PIL import Image
import numpy as np

def to8(im):
    return np.array(im.convert("RGB")).astype(np.uint8)

o = Image.open(r"D:\Evil Luce\x64\Release\textures\yae_atlas.png").convert("RGBA")
fa = Image.open(r"D:\Evil Luce\x64\Release\textures\yae_atlas_flat.png").convert("RGBA")
fb = Image.open(r"D:\Evil Luce\x64\Release\textures\yae_atlas_flatB.png").convert("RGBA")

def strip(box, scale=0.42):
    crops = [im.crop(box).convert("RGB") for im in (o, fa, fb)]
    w, h = crops[0].size
    out = Image.new("RGB", (w * 3 + 12, h), (255, 255, 255))
    for i, c in enumerate(crops):
        out.paste(c, (i * (w + 6), 0))
    return out.resize((int(out.width * scale), int(out.height * scale)))

face = strip((120, 60, 1000, 980))
cloth = strip((1060, 120, 1940, 900))
w = max(face.width, cloth.width)
out = Image.new("RGB", (w, face.height + cloth.height + 8), (255, 255, 255))
out.paste(face, (0, 0)); out.paste(cloth, (0, face.height + 8))
out.save(r"D:\Evil Luce\import\flat_preview.png")
print(out.size)

from PIL import Image
Image.MAX_IMAGE_PIXELS = None
src = r'D:\Evil Luce\x64\Release\textures\sdf_char.png'
im = Image.open(src)
CW, CH = 320, 480
idxs = [0, 1, 2, 25, 26, 27, 202, 239, 240, 241, 480, 719]
cols = 3
rows = (len(idxs) + cols - 1) // cols
out = Image.new('RGBA', (CW * cols, CH * rows), (255, 255, 0, 255))
for n, i in enumerate(idxs):
    cx, cy = i % 27, i // 27
    c = im.crop((cx * CW, cy * CH, cx * CW + CW, cy * CH + CH)).convert('RGBA')
    bg = Image.new('RGBA', (CW, CH), (255, 255, 0, 255))
    bg.alpha_composite(c)
    out.paste(bg, ((n % cols) * CW, (n // cols) * CH))
out.convert('RGB').resize((CW * cols // 2, CH * rows // 2)).save(r'D:\Evil Luce\import\cells.png')
print('ok', im.size)

from PIL import Image, ImageDraw
import os

p = r"D:\Evil Luce\import"
b = Image.open(os.path.join(p, "slime5.jpg"))      # 最终版（HUD 已修回）
BOX = (1140, 590, 1420, 790)
z = b.crop(BOX).resize((560, 400), Image.LANCZOS)
z.save(os.path.join(p, "slime_zoom.png"))

full = b.copy()
full.thumbnail((900, 900), Image.LANCZOS)

out = Image.new("RGB", (900, 24 + full.height + 30 + 400), (20, 20, 24))
d = ImageDraw.Draw(out)
d.text((8, 6), "Luce: first monster - slime (1920x1080, FPS 258)", fill=(232, 232, 238))
out.paste(full, (0, 24))
d.text((8, 24 + full.height + 8), "2x zoom: alpha ~0.46 center / 0.92 rim, eyes read through the jelly", fill=(232, 232, 238))
out.paste(z, (0, 24 + full.height + 26))
out.save(os.path.join(p, "slime_final.png"))
print("ok")

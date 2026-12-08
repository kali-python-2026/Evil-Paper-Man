from PIL import Image
im = Image.open(r"D:\Evil Luce\import\lb_screen.jpg").convert("RGB")
a = im.crop((770,630,1010,940)).resize((690,930), Image.LANCZOS)
a.save(r"D:\Evil Luce\import\lb_char_zoom.jpg", quality=92)
print("ok")

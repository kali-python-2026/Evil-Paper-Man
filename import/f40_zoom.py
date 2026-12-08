from PIL import Image
im = Image.open(r'D:\Evil Luce\import\f40_0.jpg').convert('RGB')
im.crop((820, 380, 980, 1119)).resize((160 * 5, 739 * 2), Image.LANCZOS).save(r'D:\Evil Luce\import\f40_zoom.png')
print('ok')

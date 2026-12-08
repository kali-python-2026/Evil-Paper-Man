from PIL import Image
im = Image.open(r'D:\Evil Luce\import\gold_contour_3.png').convert('RGB')
im.crop((430, 430, 1000, 610)).resize(((1000 - 430) * 3, (610 - 430) * 3), Image.NEAREST).save(r'D:\Evil Luce\import\gold_edge_zoom2.png')

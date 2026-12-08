from PIL import Image
im = Image.open(r'D:\Evil Luce\import\gold_close_2.png').convert('RGB')
im.crop((0, 760, 560, 1119)).resize((560 * 3, (1119 - 760) * 3), Image.NEAREST).save(r'D:\Evil Luce\import\gold_edge_zoom3.png')
im2 = Image.open(r'D:\Evil Luce\import\gold_close_1.png').convert('RGB')
im2.crop((0, 760, 560, 1119)).resize((560 * 3, (1119 - 760) * 3), Image.NEAREST).save(r'D:\Evil Luce\import\gold_edge_zoom4.png')

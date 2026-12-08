from PIL import Image
im = Image.open(r'D:\Evil Luce\import\gold_close_2.png').convert('RGB')
im.crop((0, 770, 700, 1040)).resize((700 * 2, (1040 - 770) * 2), Image.NEAREST).save(r'D:\Evil Luce\import\gold_edge_zoom5.png')

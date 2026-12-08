from PIL import Image
im=Image.open(r"D:\Evil Luce\import\vf_tint_final.jpg")
im.crop((740,320,1120,700)).resize((760,760),Image.LANCZOS).save(r"D:\Evil Luce\import\npr_src_zoom.jpg",quality=95)
print("ok")

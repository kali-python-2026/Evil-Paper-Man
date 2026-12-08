from PIL import Image
import numpy as np
def L(p): return np.array(Image.open(p).convert("RGB")).astype(np.float32)
imgs={k:L(rf"D:\Evil Luce\import\vf_{k}.jpg") for k in ["off","off3","08","12","thick"]}
box=(560,640,940,800)
print("静态地面（近处，应完全不变）")
for k,a in imgs.items():
    print(f"  {k:6s} L {a[box[1]:box[3],box[0]:box[2]].mean():6.1f}")
print()
print("距离分带亮度")
for y0,y1 in [(340,380),(380,420),(420,470),(470,520),(520,580)]:
    print(f"  y{y0}-{y1}: " + "  ".join(f"{k} {imgs[k][y0:y1].mean():5.1f}" for k in ["off","off3","08","12"]))

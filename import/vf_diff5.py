from PIL import Image
import numpy as np
def L(p): return np.array(Image.open(p).convert("RGB")).astype(np.float32)
d=L(r"D:\Evil Luce\import\vf_def.jpg"); o=L(r"D:\Evil Luce\import\vf_off4.jpg"); o3=L(r"D:\Evil Luce\import\vf_off3.jpg")
print("默认档 近处地面 %.1f | 关雾 %.1f" % (d[640:800,560:940].mean(), o[640:800,560:940].mean()))
for y0,y1 in [(380,420),(420,470),(470,520)]:
    print(f"  y{y0}-{y1}: 默认 {d[y0:y1].mean():5.1f} | 关 {o[y0:y1].mean():5.1f}")
print("关雾态抖动(两次独立运行整图均值): %.1f / %.1f  最大差 %.1f" % (o3.mean(), o.mean(), np.abs(o3-o).max()))

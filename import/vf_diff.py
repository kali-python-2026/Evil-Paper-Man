from PIL import Image
import numpy as np
a=np.array(Image.open(r"D:\Evil Luce\import\vf_off.jpg").convert("RGB")).astype(np.float32)
b=np.array(Image.open(r"D:\Evil Luce\import\vf_on.jpg").convert("RGB")).astype(np.float32)
d=np.abs(a-b).mean(2)
print("全图 差异 均值 %.2f  最大 %.0f  >8 的像素 %.2f%%" % (d.mean(), d.max(), 100*(d>8).mean()))
h=d.shape[0]
for y0,y1,tag in [(0,300,"天空"),(300,420,"远地平线带"),(420,560,"中景草"),(560,720,"近景草"),(720,1080,"前景/UI")]:
    print(f"  {tag:8s} 均值 {d[y0:y1].mean():5.2f}  最大 {d[y0:y1].max():4.0f}")
# 亮度变化方向
print("远地平线带 亮度 off %.1f on %.1f" % (a[300:420].mean(), b[300:420].mean()))
print("中景草     亮度 off %.1f on %.1f" % (a[420:560].mean(), b[420:560].mean()))

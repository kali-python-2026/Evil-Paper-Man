from PIL import Image
import numpy as np
def A(p): return np.array(Image.open(p).convert("RGB")).astype(np.float32)
o3=A(r"D:\Evil Luce\import\vf_off3.jpg"); o5=A(r"D:\Evil Luce\import\vf_off5.jpg")
d=A(r"D:\Evil Luce\import\vf_def.jpg"); e=A(r"D:\Evil Luce\import\vf_env.jpg")
print("关雾两次整图 diff 最大 %.1f  说明基线稳定" % np.abs(o3-o5).max())
print("近处地面  off %.1f  旧amb %.1f  新amb %.1f" % (o5[640:800,560:940].mean(), d[640:800,560:940].mean(), e[640:800,560:940].mean()))
for y0,y1 in [(380,420),(420,470),(470,520)]:
    for n,a in [("off",o5),("旧amb",d),("新amb",e)]:
        r=a[y0:y1,300:1500].reshape(-1,3)
        m=r.mean(0)
        print(f"  y{y0}-{y1} {n:6s} RGB {m[0]:6.1f}/{m[1]:6.1f}/{m[2]:6.1f}  L {r.mean():6.1f}")
    print()
print("探针区域 (1150..1600, 250..700) 旧 vs 新:")
print("  off直方图均值 %.1f / %.1f" % (o5[250:700,1150:1600].mean(), e[250:700,1150:1600].mean()))

from PIL import Image
import numpy as np
def A(p): return np.array(Image.open(p).convert("RGB")).astype(np.float32)
o3=A(r"D:\Evil Luce\import\vf_off3.jpg"); o=A(r"D:\Evil Luce\import\vf_final_off.jpg")
on=A(r"D:\Evil Luce\import\vf_final_on.jpg"); old=A(r"D:\Evil Luce\import\vf_def.jpg")
print("关雾态 vs 改造前 off3：整图均值 %.2f / %.2f" % (o3.mean(), o.mean()))
d=np.abs(o3-o); print("  差异>8 的像素占比 %.2f%%（探针区以外应只剩草摆噪声）" % ((d.max(2)>8).mean()*100))
print("  探针框 (1150..1600,250..700) 均值 off3 %.1f -> now %.1f" % (o3[250:700,1150:1600].mean(), o[250:700,1150:1600].mean()))
print()
print("近处地面 off %.1f / on %.1f" % (o[640:800,560:940].mean(), on[640:800,560:940].mean()))
for y0,y1 in [(420,470),(470,520)]:
    for n,a in [("off",o),("旧白",old),("新环境",on)]:
        r=a[y0:y1,300:1500].reshape(-1,3); m=r.mean(0)
        print(f"  y{y0}-{y1} {n:6s} {m[0]:6.1f}/{m[1]:6.1f}/{m[2]:6.1f}")
    print()

from PIL import Image
import numpy as np
def A(p): return np.array(Image.open(p).convert("RGB")).astype(np.float32)
# 检查光照是否真的换了：整图均值 + 角色框
for mode in ["off","npr"]:
    for t in ["0_front","1_side","2_back","3_reset"]:
        a=A(rf"D:\Evil Luce\import\L_{mode}_{t}.jpg")
        ch=a[330:690,920:1075]; m=ch.reshape(-1,3).mean(1)>60
        print(f"{mode:4s} {t:8s} 整图 {a.mean():6.1f}  角色框 {ch.reshape(-1,3)[m].mean():6.1f}")

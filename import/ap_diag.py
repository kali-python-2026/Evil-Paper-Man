from PIL import Image
import numpy as np
import os
prefix = r"D:\Evil Luce\import\AP_0_default"
ao = np.array(Image.open(prefix + "_off.png").convert("RGB")).astype(np.float32)
an = np.array(Image.open(prefix + "_on.png").convert("RGB")).astype(np.float32)
d = np.abs(an - ao).max(axis=2)
mask = d > 6
ys, xs = np.where(mask)
print("mask bbox", (xs.min(), ys.min(), xs.max(), ys.max()), "count", mask.sum())
# 每行变化像素数，看看是不是整幅
rows = mask.sum(axis=1)
cols = mask.sum(axis=0)
print("row>0 范围", np.where(rows > 0)[0].min(), np.where(rows > 0)[0].max())
print("col>0 范围", np.where(cols > 0)[0].min(), np.where(cols > 0)[0].max())
print("样本行 100/500/900 变化数:", rows[100], rows[500], rows[900])
vis = ao.copy()
vis[mask] = np.array([255, 0, 255], dtype=np.float32)
Image.fromarray(((vis + ao) / 2).astype(np.uint8)).resize((960, 540)).save(r"D:\Evil Luce\import\AP_maskvis.png")
# 亮度差图
dl = (an.mean(axis=2) - ao.mean(axis=2))
print("Δmean 全图", dl.mean(), " p1/p99", np.percentile(dl, 1), np.percentile(dl, 99))
Image.fromarray(np.clip(128 + dl * 3, 0, 255).astype(np.uint8)).resize((960, 540)).save(r"D:\Evil Luce\import\AP_dl.png")

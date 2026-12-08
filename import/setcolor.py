from PIL import Image
import numpy as np
p = r"D:\Evil Luce\OutPut\resources\Desktop\SET.png"
im = Image.open(p).convert("RGBA")
a = np.array(im)
print("size", im.size, "mode", im.mode)
alpha = a[:,:,3]
fg = a[alpha > 128]
print("fg pixels", len(fg), "of", alpha.size)
print("fg mean RGB", fg[:,:3].mean(axis=0))
print("fg min RGB", fg[:,:3].min(axis=0), "max", fg[:,:3].max(axis=0))
# 颜色分布粗看
cols, counts = np.unique(fg[:,:3].reshape(-1,3), axis=0, return_counts=True)
top = np.argsort(-counts)[:6]
for i in top:
    print(cols[i], counts[i])
print("alpha min/max", alpha.min(), alpha.max(), "unique alpha levels", len(np.unique(alpha)))

from PIL import Image
import numpy as np, glob, os
for p in sorted(glob.glob(r"D:\Evil Luce\import\SW2_*.jpg")):
    a = np.asarray(Image.open(p).convert("RGB")).astype(np.int16)
    m = (a[:, :, 0] > 150) & (a[:, :, 0] - a[:, :, 1] > 25) & (a[:, :, 2] > 90) & (a[:, :, 2] < a[:, :, 0])
    m[:300, :900] = False
    ys, xs = np.where(m)
    print(os.path.basename(p), len(xs), (int(xs.min()), int(ys.min()), int(xs.max()), int(ys.max())) if len(xs) else None)

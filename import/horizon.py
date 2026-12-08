from PIL import Image
import numpy as np
for n in ("m16_front", "m16_up", "m16_down", "m15_up", "m15_down"):
    im = np.asarray(Image.open("D:/Evil Luce/import/%s.jpg" % n).convert("RGB")).astype(np.int16)
    col = im[60:1000, 300, :]          # 画面左侧一列（避开角色与绿框）
    sky = (col[:, 2] > col[:, 1] + 20) & (col[:, 2] > 180)
    idx = np.where(~sky)[0]
    print(n, "天空像素占比 %.2f" % sky.mean(), "首个非天空行", (idx[0] + 60) if len(idx) else None)

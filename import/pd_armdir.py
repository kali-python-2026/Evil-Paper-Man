import numpy as np
from PIL import Image
box=(700,380,900,680)
def stats(p):
    a=np.asarray(Image.open(rf"D:\Evil Luce\import\{p}_3_reset.png").convert("RGB").crop(box)).astype(np.int16)
    r,g,b=a[...,0],a[...,1],a[...,2]
    pale=(r>225)&(g>205)&(b>190)&(r-b<70)     # 皮肤/白袖
    ys,xs=np.nonzero(pale)
    return pale.sum(), xs.mean() if len(xs) else -1, ys.mean() if len(ys) else -1
for p in ["PD0","PD16"]:
    n,cx,cy=stats(p); print(f"{p}: 浅色像素 {n:5d}  质心 x={cx:.1f} y={cy:.1f}")

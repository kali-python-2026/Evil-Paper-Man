import numpy as np
from PIL import Image
def arm(p):
    a=np.asarray(Image.open(rf"D:\Evil Luce\import\{p}_3_reset.png").convert("RGB")).astype(np.int16)
    r,g,b=a[...,0],a[...,1],a[...,2]
    m=(r>228)&(g>208)&(b>192)&(r-b<70)
    win=np.zeros_like(m); win[455:640,760:880]=True
    m&=win
    ys,xs=np.nonzero(m)
    return len(xs), xs.mean(), ys.mean()
for p in ["PD0","PD16"]:
    n,cx,cy=arm(p); print(f"{p}: n={n:5d} cx={cx:.1f} cy={cy:.1f}")

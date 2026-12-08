import numpy as np, math
from PIL import Image
g=Image.open(r"D:\Evil Luce\import\PD_engine_anim.gif")
fr=[]
for i in range(g.n_frames):
    g.seek(i); fr.append(np.asarray(g.convert("RGB")).astype(np.int16))
def arm(a):
    r,gg,b=a[...,0],a[...,1],a[...,2]
    m=(r>228)&(gg>208)&(b>192)&(r-b<70)
    m[:150,:]=False; m[520:,:]=False         # 只看胸以下到裙摆之上的手臂区
    m[:, :120]=False; m[:, 360:]=False
    ys,xs=np.nonzero(m)
    return len(xs), xs.mean(), ys.mean()
print(" 帧  n     cx     cy")
for i in range(16):
    n,cx,cy=arm(fr[i]); print(f"f{i:02d} {n:5d} {cx:6.1f} {cy:6.1f}")

import numpy as np, math
from PIL import Image
g=Image.open(r"D:\Evil Luce\import\PD_engine_anim.gif")
fr=[]
for i in range(g.n_frames):
    g.seek(i); fr.append(np.asarray(g.convert("RGB")).astype(np.int16))
def axis(a):
    r,gg,b=a[...,0],a[...,1],a[...,2]
    m=(r>228)&(gg>208)&(b>192)&(r-b<70)          # 皮肤/白袖（排除灰粉补画）
    ys,xs=np.nonzero(m)
    if len(xs)<200: return None
    x=xs-xs.mean(); y=ys-ys.mean()
    cov=np.cov(np.stack([x,y])); w,v=np.linalg.eigh(cov)
    vx,vy=v[:,np.argmax(w)]
    return len(xs), xs.mean(), ys.mean(), math.degrees(math.atan2(vy,vx))%180
for i in [0,2,4,6,8,10,12,14]:
    r=axis(fr[i])
    print(f"f{i:02d}: n={r[0]:5d} cx={r[1]:.1f} cy={r[2]:.1f} 主轴角={r[3]:.1f}°")

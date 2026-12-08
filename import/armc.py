from PIL import Image
import numpy as np
def arm_c(path):
    a=np.asarray(Image.open(path).convert("RGB")).astype(int)
    sub=a[400:560,760:900]
    r,g,b=sub[:,:,0],sub[:,:,1],sub[:,:,2]
    m=(r>235)&(g>215)&(b>200)&(r-b>18)&(r-b<45)&(r-g>10)
    ys,xs=np.where(m)
    if len(xs)<50: return None,0
    return (xs.mean()+760, ys.mean()+400), len(xs)
sets=[("old 0",r"D:\Evil Luce\import\ref\PD0_1_side.png"),("old -16",r"D:\Evil Luce\import\ref\PD16_1_side.png"),
      ("new 0",r"D:\Evil Luce\import\R0.png"),("new+1 -16",r"D:\Evil Luce\import\R16.png"),("new-1 -16",r"D:\Evil Luce\import\Rm16.png")]
res={}
for k,p in sets:
    c,n=arm_c(p); res[k]=c
    print(k, None if c is None else ("(%.1f,%.1f) n=%d"%(c[0],c[1],n)))
for a,b in [("old 0","old -16"),("new 0","new+1 -16"),("new 0","new-1 -16")]:
    if res[a] and res[b]:
        print(a,"->",b,"d=(%+.1f,%+.1f)"%(res[b][0]-res[a][0], res[b][1]-res[a][1]))

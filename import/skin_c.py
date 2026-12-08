from PIL import Image
import numpy as np

def skin_centroid(path, box=(660,300,960,720)):
    a=np.asarray(Image.open(path).convert("RGB")).astype(int)
    x0,y0,x1,y1=box
    sub=a[y0:y1,x0:x1]
    # 肤色 253,234,223 附近
    m=(np.abs(sub[:,:,0]-253)<14)&(np.abs(sub[:,:,1]-234)<16)&(np.abs(sub[:,:,2]-223)<18)
    ys,xs=np.where(m)
    if len(xs)==0: return None,0
    return (xs.mean()+x0, ys.mean()+y0), len(xs)

for tag,pa,pb in [
    ("old  PD0->PD16", r"D:\Evil Luce\import\ref\PD0_1_side.png", r"D:\Evil Luce\import\ref\PD16_1_side.png"),
    ("new  +1  -16   ", r"D:\Evil Luce\import\A0.png", r"D:\Evil Luce\import\Am16.png"),
    ("new  -1  -16   ", r"D:\Evil Luce\import\A0.png", r"D:\Evil Luce\import\Apm16.png"),
]:
    ca,na=skin_centroid(pa); cb,nb=skin_centroid(pb)
    if ca and cb:
        print(tag, "A(%.1f,%.1f) n=%d"%(ca[0],ca[1],na), "B(%.1f,%.1f) n=%d"%(cb[0],cb[1],nb),
              " d=(%+.1f,%+.1f)"%(cb[0]-ca[0], cb[1]-ca[1]))

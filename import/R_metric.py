from PIL import Image
import numpy as np
def st(p,box):
    a=np.array(Image.open(p).convert("RGB")).astype(np.float32)[box[1]:box[3],box[0]:box[2]]
    L=0.299*a[:,:,0]+0.587*a[:,:,1]+0.114*a[:,:,2]
    mx=a.max(2); mn=a.min(2); S=np.where(mx>0,(mx-mn)/np.maximum(mx,1),0)
    return L.mean(), S.mean()
sleeve=(1008,415,1075,470); dress=(985,470,1055,560); face=(965,375,1010,415)
print("off / NPR(含轮廓光) / NPR(关轮廓光, 归因用)")
for lab,box in [("薄纱袖",sleeve),("白裙",dress),("脸",face)]:
    for pos in ["0_front","1_side","2_back"]:
        lo,so=st(rf"D:\Evil Luce\import\T_{pos}.jpg",box)
        ln,sn=st(rf"D:\Evil Luce\import\N_{pos}.jpg",box)
        lr,sr=st(rf"D:\Evil Luce\import\R_{pos}.jpg",box)
        print(f"{lab:4s}{pos:8s} off L{lo:6.1f} S{so:.3f} | 有rim ΔS{sn-so:+.3f} | 无rim ΔS{sr-so:+.3f}  ΔL无rim {lr-lo:+5.1f}")
